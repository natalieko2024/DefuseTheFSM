// top-level module for testing the display and displaying a static pattern on the display

module display_tests(input logic sck, sdi, cs,
                     output logic display_dotclk = 'b0, display_de = 'b0,
                     output logic display_hsync = 'b0, display_vsync = 'b0,
                     output logic [15:0] display_rgb565 = 'b0,
                     output logic testing_flag);

    localparam int HSYNC = 10; // DOTCLK
    localparam int HBP = 22; // DOTCLK (20 by default)
    localparam int HDAT = 240; // DOTCLK
    localparam int HFP = 10; // DOTCLK (currently "effectively" 8)
    localparam int VSYNC = 2; // Lines
    localparam int VBP = 2; // Lines
    localparam int VDAT = 320; // Lines
    localparam int VFP = 4; // Lines

    logic int_osc; // 48MHz Clock; not very stable, might need to be replaced
    HSOSC #(.CLKHF_DIV("0b00")) hf_osc(.CLKHFPU(1'b1), .CLKHFEN(1'b1), .CLKHF(int_osc));

    // power-on-reset for 8 clock cycles
    (* syn_preserve = 1, keep = 1 *)
    logic [7:0] pwr_on_reset_sreg = 8'b0;
    always_ff @(posedge int_osc)
        pwr_on_reset_sreg <= {pwr_on_reset_sreg[6:0], 1'b1};
    logic reset;
    assign reset = ~pwr_on_reset_sreg[7];

    logic received_flag;
    logic [7:0] received_data;
    spi spi_peripheral(.clk(int_osc), .reset, .sck, .sdi, .cs(~cs), .sdo(), .received_flag, .received_data);

    // check for display configured message
    logic display_configured;
    always_ff @(posedge int_osc) begin
        if (reset) begin
            display_configured <= 1'b0;
        end else if (received_flag && received_data == 8'b01000001) begin
            display_configured <= 1'b1;
        end
    end


    logic [8:0] hpos_count;

    logic [7:0] current_pixel, odd_pixel, even_pixel;
    line_buffer odd_line(int_osc, 1'b0, hpos_count - 9'(HSYNC+HBP), 8'b0, odd_pixel);
    line_buffer even_line(int_osc, 1'b0, hpos_count - 9'(HSYNC+HBP), 8'b0, even_pixel);

    logic [8:0] x_pos;
    assign x_pos = (hpos_count >= 9'(HSYNC+HBP)) ? (hpos_count - 9'(HSYNC+HBP)) : 9'd0;
    assign current_pixel = x_pos[0] ? odd_pixel : even_pixel;

    // These all become 0 at same clock tick
    logic [3:0] decimated_clk; // 3MHz DOTCLK
    counter #('d15) counter0(int_osc, reset, display_configured, decimated_clk);
    counter #(HSYNC+HBP+HDAT+HFP-1) counter1(int_osc, reset, decimated_clk == 15, hpos_count); // this counter still does not add up??
    logic [8:0] vpos_count;
    counter #(VSYNC+VBP+VDAT+VFP-1) counter2(int_osc, reset, hpos_count == (HSYNC+HBP+HDAT+HFP-1) && (decimated_clk == 15), vpos_count);

    logic [15:0] decoded_color;
    palette_decoder color_decoder(int_osc, current_pixel, decoded_color);


    // check pg 49 in ILI9341V PDF
    // synch display logic
    always_ff @(posedge int_osc) begin
        if (decimated_clk == 3) begin
            display_dotclk <= 0;
        end else if (decimated_clk == 4) begin // a bit after falling edge of dotclk
            display_de <= (hpos_count >= 9'(HSYNC+HBP) && hpos_count < 9'(HSYNC+HBP+HDAT) && 
                           vpos_count >= 9'(VSYNC+VBP) && vpos_count < 9'(VSYNC+VBP+VDAT));
            display_rgb565 <= (hpos_count >= 9'(HSYNC+HBP) && hpos_count < 9'(HSYNC+HBP+HDAT) && 
                               vpos_count >= 9'(VSYNC+VBP) && vpos_count < 9'(VSYNC+VBP+VDAT)) ? 
                               decoded_color : 16'b0; // all black on the porches
            display_hsync <= ~(hpos_count < HSYNC); // which clock edge do we want to update at?
            display_vsync <= ~(vpos_count < VSYNC);
        end else if (decimated_clk == 11) begin
            display_dotclk <= 1;
        end
    end

    // test the multiplication
    logic [17:0] dsp_test_prod;
    logic mult_test;
    always_ff @(posedge int_osc) begin
        dsp_test_prod <= hpos_count * vpos_count;
        mult_test     <= ^dsp_test_prod; // Reduction XOR keeps all 18 bits alive
    end

    // --- Scope Debug TX on testing_flag (12 MHz = 83.3 ns/bit, Idle Low, MSB-first) ---
    logic [1:0] dbg_div;
    logic [3:0] dbg_cnt;
    logic [8:0] dbg_sr;

    always_ff @(posedge int_osc) begin
        if (reset) begin
            dbg_div <= 2'd0;
            dbg_cnt <= 4'd0;
            dbg_sr  <= 9'd0;
        end else if (received_flag) begin
            dbg_sr  <= {1'b1, received_data}; // Start pulse '1' + 8 data bits (MSB first)
            dbg_cnt <= 4'd9;
            dbg_div <= 2'd0;
        end else if (dbg_cnt != 4'd0) begin
            dbg_div <= dbg_div + 1'b1;
            if (dbg_div == 2'd3) begin
                dbg_sr  <= {dbg_sr[7:0], 1'b0}; // Shift left, return to 0
                dbg_cnt <= dbg_cnt - 1'b1;
            end
        end
    end

    //assign testing_flag = (dbg_cnt != 4'd0) ? dbg_sr[8] : 1'b0;
    assign testing_flag = display_configured;

endmodule

