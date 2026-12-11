#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "Vtop.h"
#include "Vtop___024root.h"
#include "verilated.h"
#include "verilated_fst_c.h"
#include "verilated_syms.h"
#include "tb_assertions.hpp"

namespace {

// --- Configurable Simulation Parameters ---
// Must be >= 10 so the 8-cycle hardware power-on reset (pwr_on_reset_sreg) completes first
constexpr uint64_t WAIT_CYCLES   = 200;
constexpr int      TARGET_FRAMES = 2;    // Number of full frames to simulate after enabling
constexpr bool     ENABLE_TRACE  = true; // Dump waveform.fst for logic signals (set false for max speed)
constexpr bool     SAVE_PPM      = true; // Save each captured frame as frame_N.ppm
constexpr bool     SAVE_MEM_HEX  = true; // Auto-discover and dump all SPRAM & EBR arrays as .hex files

static_assert(WAIT_CYCLES >= 10,
              "WAIT_CYCLES must be >= 10 so hardware power-on reset finishes before enabling display.");

// Display geometry (must match localparams in HDL_parameters.sv)
constexpr int HDAT = 240;
constexpr int VDAT = 320;

// Safety cap: ~1.48M cycles/frame * (TARGET_FRAMES + 1) + WAIT_CYCLES
constexpr uint64_t MAX_CYCLES = WAIT_CYCLES + 2'600'000ULL * (TARGET_FRAMES + 1);

// Helper to write a 240x320 RGB565 buffer to a standard PPM image
void write_ppm(const std::string& filename, const std::vector<uint16_t>& pixels) {
    std::ofstream out(filename, std::ios::binary);
    out << "P6\n" << HDAT << " " << VDAT << "\n255\n";
    for (size_t i = 0; i < HDAT * VDAT; ++i) {
        uint16_t p = (i < pixels.size()) ? pixels[i] : 0;
        uint8_t r = ((p >> 11) & 0x1F) << 3;
        uint8_t g = ((p >> 5)  & 0x3F) << 2;
        uint8_t b = ( p        & 0x1F) << 3;
        out.put(static_cast<char>(r));
        out.put(static_cast<char>(g));
        out.put(static_cast<char>(b));
    }
    std::cout << "[TB] Saved " << filename << " (" << pixels.size() << " pixels captured)\n";
}

// Convert "TOP.top.spram1" + "mem" -> "top__spram1__mem"
std::string sanitize_hier_name(const std::string& scope_name, const std::string& var_name) {
    std::string full = scope_name + "." + var_name;
    if (full.rfind("TOP.", 0) == 0) {
        full.erase(0, 4);
    }
    std::replace(full.begin(), full.end(), '.', '_');
    return full;
}

// Automatically iterate through all Verilator scopes and dump every unpacked memory array to .hex
void dump_all_public_memories(VerilatedContext* contextp, const std::string& tag) {
    const VerilatedScopeNameMap* scopes = contextp->scopeNameMap();
    if (!scopes) {
        std::cerr << "[TB] WARNING: scopeNameMap() is null (build with --vpi to enable memory reflection).\n";
        return;
    }

    int dumped_count = 0;
    for (const auto& [scope_name, scopep] : *scopes) {
        VerilatedVarNameMap* vars = scopep->varsp();
        if (!vars) continue;

        for (const auto& [var_name, var] : *vars) {
            // In Verilator, dims() counts packed (dim 0) + unpacked (dim 1+) dimensions.
            // A multi-bit memory array like logic [15:0] mem [0:16383] has dims() == 2.

            const int bit_width = std::abs(var.left(0) - var.right(0)) + 1;
            const int depth     = std::abs(var.left(1) - var.right(1)) + 1;

            // Skip tiny non-memory arrays (<= 8 entries) if any
            if (depth <= 8) continue;

            const int hex_digits = (bit_width + 3) / 4;
            const std::string base = sanitize_hier_name(scope_name, var_name);
            const std::string filename = base + "_" + tag + ".hex";

            std::ofstream out(filename);
            if (!out) {
                std::cerr << "[TB] ERROR: Failed to open " << filename << "\n";
                continue;
            }

            out << std::hex << std::setfill('0');
            for (int idx = 0; idx < depth; ++idx) {
                uint64_t val = 0;
                switch (var.vltype()) {
                    case VLVT_UINT8:
                        val = static_cast<const CData*>(var.datap())[idx];
                        break;
                    case VLVT_UINT16:
                        val = static_cast<const SData*>(var.datap())[idx];
                        break;
                    case VLVT_UINT32:
                        val = static_cast<const IData*>(var.datap())[idx];
                        break;
                    case VLVT_UINT64:
                        val = static_cast<const QData*>(var.datap())[idx];
                        break;
                    default: {
                        // Wide words (> 64 bits): read lower 64 bits from WData chunks
                        const int words_per_entry = (bit_width + 31) / 32;
                        const auto* wptr = static_cast<const WData*>(var.datap()) + idx * words_per_entry;
                        val = wptr[0];
                        break;
                    }
                }
                out << std::setw(hex_digits) << val << '\n';
            }

            std::cout << "[TB] Dumped " << filename
                      << " (" << depth << " x " << bit_width << "-bit)\n";
            ++dumped_count;
        }
    }

    if (dumped_count == 0) {
        std::cerr << "[TB] WARNING: No unpacked memory arrays found. "
                  << "Ensure /*verilator public_flat_rw*/ is set on your SPRAM/EBR arrays.\n";
    }
}

}

int main(int argc, char** argv) {
    auto contextp = std::make_unique<VerilatedContext>();
    contextp->commandArgs(argc, argv);
    contextp->traceEverOn(ENABLE_TRACE);

    auto top = std::make_unique<Vtop>(contextp.get(), "TOP");

    std::unique_ptr<VerilatedFstC> tfp;
    if (ENABLE_TRACE) {
        tfp = std::make_unique<VerilatedFstC>();
        top->trace(tfp.get(), 99);
        tfp->open("waveform.fst");
    }

    constexpr bool FAIL_FAST = false; // Set true to stop immediately on first violation
    const std::string GOLDEN_PPM_PATH = "golden_frame.ppm";

    tb_assert::VerificationSuite suite(FAIL_FAST);
    suite.add<tb_assert::IdleDisableCheck>();
    suite.add<tb_assert::DotclkTimingCheck>();
    suite.add<tb_assert::SyncAndBlankingCheck>();
    suite.add<tb_assert::FrameIntegrityCheck>(TARGET_FRAMES, /*expect_static_frames=*/true);
    suite.add<tb_assert::GoldenPpmCheck>(GOLDEN_PPM_PATH);
    suite.add<tb_assert::BackgroundScalingCheck>(/*y_start=*/0, /*y_end_exclusive=*/8);

    // Idle SPI inputs (cs is active-low in top: .cs(~cs))
    top->sck = 0;
    top->sdi = 0;
    top->cs  = 1;

    // Convenience references to internal signals exposed via verilator.vlt
    auto& sim_clk            = top->rootp->top__DOT__clk_and_rst_inst__DOT__hf_osc__DOT__sim_clk;
    auto& display_configured = top->rootp->top__DOT__spi_handler_inst__DOT__display_configured;

    auto dump_all_memories = [&](const std::string& tag) {
        if (!SAVE_MEM_HEX) return;
        top->eval();
        dump_all_public_memories(contextp.get(), tag);
    };

    auto tick = [&]() {
        // Rising edge of 48 MHz int_osc (~10.4 ns half-period -> 10 time units)
        sim_clk = 1;
        top->eval();
        if (tfp) tfp->dump(contextp->time());
        contextp->timeInc(10);

        // Falling edge
        sim_clk = 0;
        top->eval();
        if (tfp) tfp->dump(contextp->time());
        contextp->timeInc(10);
    };

    // Initial hardware power-on state at t = 0:
    // SP256K initial block loads the .mem file at t = 0, while display_configured starts disabled (0).
    sim_clk            = 0;
    display_configured = 0;
    top->eval();
    dump_all_memories("init");

    uint64_t cycle = 0;
    int frames_completed = 0;
    bool prev_vsync  = true;
    bool prev_dotclk = false;
    bool in_frame    = false;

    std::vector<uint16_t> frame_buf;
    frame_buf.reserve(HDAT * VDAT);

    std::cout << "[TB] Cycle 0: SPRAM initialized from .mem, display_configured = 0 (disabled)\n";
    std::cout << "[TB] Waiting " << WAIT_CYCLES << " cycles (covering 8-cycle POR + setup)...\n";

    bool startup_done = false;

    while (!contextp->gotFinish() && frames_completed < TARGET_FRAMES && cycle < MAX_CYCLES) {
        if (cycle < WAIT_CYCLES) {
            display_configured = 0;
        } else {
            if (cycle == WAIT_CYCLES) {
                std::cout << "[TB] Cycle " << cycle
                          << ": asserting display_configured = 1 (testing_flag = "
                          << static_cast<int>(top->testing_flag) << ")\n";
            }
            display_configured = 1;
        }

        tick();
        ++cycle;

        // Only sample display outputs once display_configured is enabled
        if (!display_configured) {
            prev_dotclk = top->display_dotclk;
            prev_vsync  = top->display_vsync;
            continue;
        }

        // Sample display outputs on rising edge of display_dotclk
        bool dotclk = top->display_dotclk;
        bool vsync  = top->display_vsync;

        if (dotclk && !prev_dotclk) {
            // 2. Per-DOTCLK posedge checks (HSYNC/VSYNC/DE geometry & black porches)
            suite.on_dotclk_posedge(cycle, *top);

            // Always capture frame_buf so frame checks run even when SAVE_PPM == false
            if (in_frame && top->display_de) {
                frame_buf.push_back(top->display_rgb565);
            }

            if (prev_vsync && !vsync) {
                if (in_frame) {
                    const std::string frame_tag = "frame_" + std::to_string(frames_completed);
                    if (SAVE_PPM) {
                        write_ppm(frame_tag + ".ppm", frame_buf);
                    }
                    dump_all_memories(frame_tag);

                    // 3. Per-frame checks (pixel count, determinism, golden PPM diff)
                    suite.on_frame_complete(frames_completed, cycle, frame_buf);

                    ++frames_completed;
                    std::cout << "[TB] Completed frame " << frames_completed
                              << " at cycle " << cycle << "\n";
                    frame_buf.clear();
                } else {
                    in_frame = true;
                }
            }
            prev_vsync = vsync;
        }
        prev_dotclk = dotclk;
    }

    if (cycle >= MAX_CYCLES) {
        std::cerr << "[TB] WARNING: Hit MAX_CYCLES (" << MAX_CYCLES
                  << ") before completing " << TARGET_FRAMES << " frames.\n";
    }

    suite.on_sim_end(frames_completed, cycle);

    top->final();
    if (tfp) tfp->close();
    return suite.report_and_exit_code();
}
