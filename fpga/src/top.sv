// top-level module for testing the display and displaying a static pattern on the display

module top(input logic sck, sdi, cs,
           output logic display_dotclk, display_de,
           output logic display_hsync, display_vsync,
           output logic [15:0] display_rgb565,
           output logic testing_flag);

    import HDL_parameters::*;

    logic clk, reset;
    clk_and_rst clk_and_rst_inst(.clk, .reset);

    // SPI BLOCK
    logic display_configured;
    spi_data_handler spi_handler(.clk, .reset, .sck, .sdi, .cs, .display_configured);

    logic [8:0] next_y;
    assign next_y = vpos_count - 9'(VSYNC + VBP - 1); // 0..319 during pre-fill lines
    logic [8:0] hpos_count; // position on visible & invisible canvas
    logic [8:0] vpos_count;

    logic spram1_we;
    logic [13:0] startup_addr;
    logic [15:0] startup_data;
    generate_startup_data startup_dat_gen(.clk, .reset, .spram1_we, .startup_addr, .startup_data);

    // WRITE BACKGROUND PIXELS TO LINE BUFFERS
    logic [3:0] dotclk_count;
    

    logic [7:0] background_pixel;
    logic copy_background;
    counter #(HDAT-1) counter_bg(.clk, 
        .reset(~copy_background), 
        .enable(copy_background), 
        .count(background_pixel)); // only active until background written


    always_ff @(posedge clk) begin
        if (reset) begin
            copy_background <= 1'b0;
        end else if (hpos_count == 0 && dotclk_count == 0 && vpos_count >= (VSYNC + VBP - 1) && vpos_count <= (VSYNC + VBP + VDAT - 2)) begin
            // valid vertical data region - 1
            copy_background <= 1'b1; // Start at HSYNC for lines 0..319
        end else if (background_pixel >= HDAT-1) begin
            copy_background <= 1'b0; // Stop after 240th pixel (index 239)
        end
    end

    logic [13:0] spram1_read_addr;
    assign spram1_read_addr = {next_y[8:1], background_pixel[7:2]};
    logic [15:0] spram1_data_out;

    // write it on every single count, but something something
    SP256K spram1( // TODO this stays in the top module (with lower-down interconnects)
        .DI(startup_data),
        .AD(spram1_we ? startup_addr : spram1_read_addr),
        .MASKWE(4'b1111),
        .WE(spram1_we),
        .CS(1'b1), //fuck power efficiency
        .CK(clk),
        .STDBY(1'b0),
        .SLEEP(1'b0),
        .PWROFF_N(1'b1),
        .DO(spram1_data_out));

    // TODO expand this to also MUX the signals if coming from background or overlay
    logic [7:0] lb_write_idx;
    logic [7:0] lb_write_data;
    logic lb_write_en;
    always_ff @(posedge clk) begin
        lb_write_en <= copy_background;
        lb_write_idx <= background_pixel; // 1-cycle delayed background_pixel to match SPRAM latency
    end
    assign lb_write_data = lb_write_idx[1] ? spram1_data_out[15:8] : spram1_data_out[7:0];


    // LINE BUFFERS
    logic [7:0] odd_line_pixel, even_line_pixel;
    logic [7:0] x_pixel_pos, y_pixel_pos; // making stuff a bit easier
    assign x_pixel_pos = hpos_count - 9'(HSYNC+HBP);
    assign y_pixel_pos = vpos_count - 9'(VSYNC+VBP);

    line_buffer odd_line (.clk, 
        .write_en(lb_write_en && next_y[0]), 
        .read_index(x_pixel_pos), 
        .write_index(lb_write_idx), 
        .data_in(lb_write_data), 
        .data_out(odd_line_pixel));

    line_buffer even_line(.clk, 
        .write_en(lb_write_en && !next_y[0]), 
        .read_index(x_pixel_pos), 
        .write_index(lb_write_idx), 
        .data_in(lb_write_data), 
        .data_out(even_line_pixel));

    logic [7:0] current_pixel;
    assign current_pixel = y_pixel_pos[0] ? odd_line_pixel : even_line_pixel;
    display_output display_output_inst(.clk, .reset,
        .display_en(display_configured),
        .current_pixel,
        .dotclk_count,
        .hpos_count,
        .vpos_count,
        .display_dotclk,
        .display_de,
        .display_hsync,
        .display_vsync,
        .display_rgb565);

    // RANDOM TESTS

    assign testing_flag = lb_write_en;

endmodule


// TODO write 1 more module: background fetcher/handler
