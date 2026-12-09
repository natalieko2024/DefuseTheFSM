module background_to_linebuffers(input logic clk, reset,
                                 input logic [3:0] dotclk_count,
                                 input logic [8:0] hpos_count,
                                 input logic [8:0] vpos_count,
                                 input logic [8:0] next_y_sync,
                                 output logic [7:0] background_pixel,
                                 output logic copy_background);

    import HDL_parameters::*;

    logic in_prefill_lines;
    assign in_prefill_lines = (vpos_count >= (VSYNC + VBP - 1)) && (vpos_count <= (VSYNC + VBP + VDAT - 2));

    always_ff @(posedge clk) begin
        if (reset) begin
            copy_background <= 1'b0;
        end else if (hpos_count == 0 && dotclk_count == 0 && in_prefill_lines) begin
            // valid vertical data region - 1
            copy_background <= 1'b1; // Start at HSYNC for lines 0..319
        end else if (background_pixel >= HDAT-1) begin
            copy_background <= 1'b0; // Stop after 240th pixel (index 239)
        end
    end

    counter #(HDAT-1) counter_bg(.clk, 
        .reset(~copy_background), 
        .enable(copy_background), 
        .count(background_pixel)); // only active until background written

endmodule
