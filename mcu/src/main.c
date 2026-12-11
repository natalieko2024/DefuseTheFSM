// main.c
// Natalie Ko
// nko@g.hmc.edu
// 15 Nov 2026
// Main loop

#include "STM32L432KC.h"
#include <math.h>
#include "main.h"
#include "ILI9341V.h"
#include "sprite.h"
#include "game.h"
#include "mic.h"
#include "encoder.h"

// 4 encoder speeds (rev/s)
static const float target_speed[4] = { 1.0f, 1.5f, 2.0f, 2.5f };

// Whistle frequencies **RETUNE ON DEMO DAY**
static const float whistle_hz[4] = { 697.0f, 767.0f, 844.0f, 910.0f };

int main(void) {

    configureFlash();      
    configureClock();      // 80MHz PLL

    gpioEnable(GPIO_PORT_A);
    gpioEnable(GPIO_PORT_B);
    gpioEnable(GPIO_PORT_C);

    pinMode(SOLENOID_PIN, GPIO_OUTPUT);
    digitalWrite(SOLENOID_PIN, 0);  // default solenoid not triggered just in case

    initButtons();

    RCC->APB2ENR |= (RCC_APB2ENR_TIM16EN);
    initTIM(TIM16);

    RCC->APB2ENR |= (RCC_APB2ENR_SPI1EN);
    // we have 80MHz clock
    // ILI9341V needs at least 100 ns per clock when writing, so 10 MHz maximum
    // Read needs 150 ns, so ~6.6 MHz maximum (Section 18.3)
    // br (set by f_clk/value) = 0b011 gives 5 MHz -> choosing this bc within both
    initSPI(0b011, 0, 0);
    inputPullup(WIRE_IN_PIN);    // after initSPI: takes PB4 back from SPI MISO

    // configure display for 16-bit RGB mode
    initDisplay();
    delay_millis(TIM16, 2000);

    // send all sprites and background to FPGA
    // hideAllSprites needed at start and end otherwise glitchy, still not sure why
    hideAllSprites();
    sendBackgroundFill(0x0F);
    initSprites();
    hideAllSprites();
    showSprite(ID_TITLE, 1);     // default puzzle 1 setup sprites

    // send display configured message to FPGA
    sendData(NULL, 0b0, 0b0, 0b1, 0b0, 0b00001, 0b0);

    mic_init(whistle_hz, 4);
    encoder_init();              // this also starts TIM15

    // Puzzle 1
    // Users do wordle but with 4 color inputs

    int secret[4];    // colour order
    int secret_flag = 0;    // flag for colors randomized
    int solved = 0;   // only consider puzzle solved if all 4 green by 5th try

    for (int r = 0; r < MAX_GUESSES && !solved; r++) {
        for (int c = 0; c < 4; c++) showSprite(ID_BOARD(r, c), 1);   // new row of empty slots

        int guess[4], result[4];
        for (int c = 0; c < 4; c++) {
            guess[c] = waitButton();
            if (!secret_flag) { 
                makeSecret(secret);   // random color order generator
                secret_flag = 1;    // set flag
            }
            setSlot(r, c, pending[guess[c]]);   // show what was entered
        }
        
        // compare guesses with secret to get results
        score(secret, guess, result);
        int greens = 0;
        for (int c = 0; c < 4; c++) {
            int g = guess[c];
            // put results on the screen
            setSlot(r, c, result[c] == 2 ? green[g] : result[c] == 1 ? yellow[g] : red[g]);
            if (result[c] == 2) greens++;
        }

        solved = (greens == 4);
    }

    // trigger loser logic if not solved
    if (!solved) lose();

    delay_millis(TIM16, 2000);   // all-green row stays on screen for 2sec

    // Puzzle 2
    // users have to whistle in found color order

    float level[4], energy, s;
    float speed    = 0.0f;   // latest measured speed
    int   stage    = 0;      // 0-3
    int   progress = 0;      // blocks held so far in this stage
    int   wrong    = 0;      // wrong blocks in a row
    int   idle     = 0;      // idle blocks in a row
    int   waiting  = 0;      // between stages
    int   rest     = 0;      // blocks waited so far between stages
    int   holding  = 0;      // "HOLD IT" on screen

    hideAllSprites();
    placeSprite(ID_COLOR, COLOR_X, COLOR_Y, pending[secret[0]]);
    showSprite(ID_COLOR, 1);
    showSprite(ID_STG(0), 1);

    // Mic level readouts for each frequency: very LLM but reviewed
    const uint8_t  dbg_x[4] = { 24, 136, 24, 136 };
    const uint16_t dbg_y[4] = { 216, 216, 244, 244 };
    int shown_level[4] = { -1, -1, -1, -1 };
    int shown_energy   = -1;
    for (int i = 0; i < 4; i++) {
        placeSpriteScaled(ID_DBG_KEY(i), dbg_x[i] - 16, dbg_y[i] + 5, 0, pending[i]);   // put sprite of color corresponding to frequency
        showNumber(ID_DBG_LEVEL(i), dbg_x[i], dbg_y[i], 0.0f, &shown_level[i]);   // level of each frequency input
        showSprite(ID_DBG_KEY(i), 1);   // colors next to levels
        for (int k = 0; k < 4; k++) showSprite(ID_DBG_LEVEL(i) + k, 1);
    }
    showNumber(ID_DBG_ENERGY, 80, 276, 0.0f, &shown_energy);    // overall input audio energy
    for (int k = 0; k < 4; k++) showSprite(ID_DBG_ENERGY + k, 1);


    while (stage < 4) {
        if (!mic_read(level, &energy)) continue;          // new mic block every 32.8 ms

        // update each level and overall energy sprites
        for (int i = 0; i < 4; i++)
            showNumber(ID_DBG_LEVEL(i), dbg_x[i], dbg_y[i], level[i], &shown_level[i]);
        showNumber(ID_DBG_ENERGY, 80, 276, energy > 1.0f ? log10f(energy) : 0.0f, &shown_energy);

        // which whistle (if any) is clearly playing
        int best = 0;
        for (int t = 1; t < 4; t++) if (level[t] > level[best]) best = t;
        float second = 0.0f;
        for (int t = 0; t < 4; t++) if (t != best && level[t] > second) second = level[t];
        int winner = -1;
        if (energy > MIN_ENERGY && level[best] > DOMINANCE * second) winner = best;

        int want      = secret[stage];                    // colour at this position of the secret
        int ok        = (winner == want);
        int whistling = (winner >= 0);                    // any clear whistle


        if (waiting) {
            if (whistling) {
                rest = 0;                                 // still whistling: wait for silence -> this is so users dont auto start failing next stage
            } else if (++rest >= REST_BLOCKS) {
                waiting = 0;                              // next stage is ready
                showSprite(ID_DONE(stage - 1), 0);
                placeSprite(ID_COLOR, COLOR_X, COLOR_Y, pending[secret[stage]]);
                showSprite(ID_COLOR, 1);
                showSprite(ID_STG(stage), 1);
            }
            continue;                                     // no progress, no penalties while waiting
        }

        // "HOLD IT" while the right whistle is playing
        if (ok != holding) {
            showSprite(ID_HOLDIT, ok);
            holding = ok;
        }

        if (ok) {                                         // right whistle
            progress++;
            wrong = 0;
            idle  = 0;
        } else if (whistling) {                           // wrong whistle
            idle = 0;
            // start counting wrong blocks and if it reaches maximum player loses
            if (++wrong > WRONG_BLOCKS) {
                lose();
            }
        } else {                                          // silence
            wrong = 0;
            if (progress > 0 && ++idle > IDLE_BLOCKS) {
                progress = 0;                             // stopped partway (ex. user ran out of air): start stage over (NOT A FAILURE MODE)
                idle = 0;
            }
        }

        // stage done if right whistle is held for enough blocks
        if (progress >= WHISTLE_HOLD_COUNT) {             
            showSprite(ID_STG(stage), 0);
            showSprite(ID_COLOR, 0);
            showSprite(ID_HOLDIT, 0);
            holding = 0;
            showSprite(ID_DONE(stage), 1);
            stage++;
            progress = 0;
            wrong = 0;
            idle = 0;
            waiting = 1;                                  // pause and check inputs before next stage
            rest = 0;
        }
    }
    delay_millis(TIM16, 2000);                            // 2 second hold for reading

    // Puzzle 3
    // Users have to spin encoder at a certain speed

    int shown_fb   = -1;     // speed message on screen (ID_SLOW / ID_FAST / ID_HOLDIT), -1 = none
    int shown_now  = -1;     // speed values on screen (hundredths), -1 = not drawn yet
    int shown_goal = -1;

    stage = 0; progress = 0; wrong = 0; idle = 0; waiting = 0; rest = 0;

    hideAllSprites();

    // speed readout for player speed and intended speed
    placeSprite(ID_LBL_NOW,  NUM_X - 8 - 60, NOW_Y,  &lblnow);
    placeSprite(ID_LBL_GOAL, NUM_X - 8 - 68, GOAL_Y, &lblgoal);
    showNumber(ID_NOW, NUM_X,  NOW_Y,  speed,           &shown_now);
    showNumber(ID_GOAL, NUM_X, GOAL_Y, target_speed[0], &shown_goal);
    showSprite(ID_LBL_NOW, 1);
    showSprite(ID_LBL_GOAL, 1);
    for (int i = 0; i < 4; i++) { showSprite(ID_NOW + i, 1); showSprite(ID_GOAL + i, 1); }
    showSprite(ID_STG(0), 1);

    while (stage < 4) {
        // collect speed every 250ms
        if (encoder_update(&s)) {
            speed = s;
            showNumber(ID_NOW, NUM_X, NOW_Y, speed, &shown_now);
        }
        if (!mic_read(level, &energy)) continue;          // mic blocks used as a 32.8 ms tick

        float target   = target_speed[stage];
        int   at_speed = fabsf(speed - target) <= SPEED_TOL * target;
        int   too_slow = speed < target * (1.0f - SPEED_TOL);
        int   too_fast = speed > target * (1.0f + SPEED_TOL);
        int   spinning = (speed > SPIN_MIN);              // confirm motor is turning

        // same as microphone, wait until stopped before next stage starts reading
        if (waiting) {
            if (++rest >= REST_BLOCKS) {
                waiting = 0;
                showSprite(ID_DONE(stage - 1), 0);
                showNumber(ID_GOAL, NUM_X, GOAL_Y, target, &shown_goal);
                showSprite(ID_STG(stage), 1);
            }
            continue;
        }

        // speed message (slow/fast/good)
        // only changes when state changes
        int fb = too_slow ? ID_SLOW : too_fast ? ID_FAST : ID_HOLDIT;
        if (fb != shown_fb) {
            if (shown_fb >= 0) showSprite(shown_fb, 0);
            showSprite(fb, 1);
            shown_fb = fb;
        }

        if (at_speed) {                                   // right speed (within 15% tolerance)
            progress++;
            wrong = 0;
            idle  = 0;
        } else if (spinning) {                            // wrong speed
            idle = 0;
            if (++wrong > WRONG_BLOCKS) {
                lose();
            }
        } else {                                          
            wrong = 0;
            if (progress > 0 && ++idle > IDLE_BLOCKS) {
                progress = 0;                             // stopped partway (ex. something wrong with motor): start this stage over (NOT A FAILURE MODE)
                idle = 0;
            }
        }

        // stage done if speed is within tolerance for enough blocks
        if (progress >= HOLD_COUNT) {
            showSprite(ID_STG(stage), 0);
            showSprite(shown_fb, 0);
            shown_fb = -1;
            showSprite(ID_DONE(stage), 1);                
            stage++;
            progress = 0;
            wrong = 0;
            idle = 0;
            waiting = 1;
            rest = 0;
        }
    }
    delay_millis(TIM16, 2000);                            // 2sec for reading

    // Puzzle 4
    // users have to pull the red wire

    hideAllSprites();
    showSprite(ID_REDWIRE, 1);

    int pulled = 0;
    // need to pull it within 5sec
    // this samples the pin on repeat
    for (int t = 0; t < WIRE_MS / 10 && !pulled; t++) {
        pulled = (digitalRead(WIRE_IN_PIN) == 1);       // wire pulled out: pin pulled up
        delay_millis(TIM16, 10);
    }
    if (!pulled) lose();

    showEnd(&youwin);            // "YOU DEFUSED THE BOMB!"
    while (1);
}
