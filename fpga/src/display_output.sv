module display_output(input logic clk, reset,
                      input logic display_en,
                      input logic [7:0] current_pixel,
                      output logic [3:0] dotclk_count, // 3MHz
                      output logic [8:0] hpos_count, vpos_count, // on display/nodisplay region
                      output logic display_dotclk, display_de,
                      output logic display_hsync, display_vsync,
                      output logic [15:0] display_rgb565);

    import HDL_parameters::*;

    // CLOCKING THE DISPLAY SIGNALS
    // These all become 0 at same clock tick
    counter #('d15) dotclk_counter(.clk, .reset, 
        .enable(display_en), 
        .count(dotclk_count));

    counter #(HSYNC+HBP+HDAT+HFP-1) hpos_counter(.clk, .reset, 
        .enable(dotclk_count == 15), 
        .count(hpos_count));

    counter #(VSYNC+VBP+VDAT+VFP-1) vpos_counter(.clk, .reset, 
        .enable(hpos_count == (HSYNC+HBP+HDAT+HFP-1) && (dotclk_count == 15)), 
        .count(vpos_count));

    // PALETTE DECODER
    logic [15:0] decoded_color;
    palette_decoder color_decoder(clk, current_pixel, decoded_color);

    // SYNC DISPLAY LOGIC
    always_ff @(posedge clk) begin
        if (dotclk_count == 3) begin
            display_dotclk <= 0;
        end else if (dotclk_count == 4) begin // a bit after falling edge of dotclk
            display_de <= (hpos_count >= 9'(HSYNC+HBP) && hpos_count < 9'(HSYNC+HBP+HDAT) && 
                           vpos_count >= 9'(VSYNC+VBP) && vpos_count < 9'(VSYNC+VBP+VDAT));
            display_rgb565 <= (hpos_count >= 9'(HSYNC+HBP) && hpos_count < 9'(HSYNC+HBP+HDAT) && 
                               vpos_count >= 9'(VSYNC+VBP) && vpos_count < 9'(VSYNC+VBP+VDAT)) ? 
                               decoded_color : 16'b0; // all black on the porches
            display_hsync <= ~(hpos_count < HSYNC); // which clock edge do we want to update at?
            display_vsync <= ~(vpos_count < VSYNC);
        end else if (dotclk_count == 11) begin
            display_dotclk <= 1;
        end
    end

endmodule
