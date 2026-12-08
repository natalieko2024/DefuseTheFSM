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
    logic [2:0] spi_spram_nr_write_en;
    logic [4:0] spi_ebr_nr_write_en;
    logic [7:0] spi_ebr_write_addr;
    logic [13:0] spi_spram_write_addr;
    logic [15:0] spi_write_data;
    logic display_configured;

    spi_data_handler spi_handler_inst(.clk,
        .reset,
        .sck,
        .sdi,
        .cs,
        .display_configured,
        .ebr_nr_write_en(spi_ebr_nr_write_en),
        .ebr_write_addr(spi_ebr_write_addr),
        .spram_nr_write_en(spi_spram_nr_write_en),
        .spram_write_addr(spi_spram_write_addr),
        .write_data(spi_write_data));




    logic [8:0] vpos_count;
    logic [8:0] next_y;
    assign next_y = vpos_count - 9'(VSYNC + VBP - 1); // 0..319 during pre-fill lines
    logic [8:0] hpos_count; // position on visible & invisible canvas


    // WRITE BACKGROUND PIXELS TO LINE BUFFERS
    logic [3:0] dotclk_count;

    logic [7:0] background_pixel;
    logic copy_background;
    counter #(HDAT-1) counter_bg(.clk, 
        .reset(~copy_background), 
        .enable(copy_background), 
        .count(background_pixel)); // only active until background written


    logic [8:0] next_y_sync;
    logic in_prefill_lines;
    assign in_prefill_lines = (vpos_count >= (VSYNC + VBP - 1)) && (vpos_count <= (VSYNC + VBP + VDAT - 2));

    always_ff @(posedge clk) begin
        next_y_sync <= next_y;
    end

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

    logic sprite_reset, sprite_enable, sprite_done;

    // Hold sprite FSM in reset until background finishes writing to the linebuffer, then run until sprite_done
    logic bg_lb_write_en;
    assign sprite_reset = reset || !in_prefill_lines || copy_background || bg_lb_write_en;
    assign sprite_enable = !sprite_reset && !sprite_done;

    logic in_prefill_lines_r;
    logic sprite_reset_r;
    (* syn_maxfan = 16 *) logic sprite_enable_r; // lets Radiant replicate near R1C1 & R26C1 SPRAMs
    // from gemini timing issues debugging

    always_ff @(posedge clk) begin
        in_prefill_lines_r <= (vpos_count >= (VSYNC + VBP - 1)) &&
                              (vpos_count <= (VSYNC + VBP + VDAT - 2));
        sprite_reset_r     <= reset || !in_prefill_lines_r || copy_background || bg_lb_write_en;
        sprite_enable_r    <= !sprite_reset_r && !sprite_done;
    end

    logic [13:0] spram1_background_addr;
    assign spram1_background_addr = {next_y[8:1], background_pixel[7:2]};
    logic spram1_we;
    logic spram2_we;
    logic spram3_we;
    logic spram4_we;
    logic [15:0] spram1_data_in;
    logic [15:0] spram2_data_in;
    logic [15:0] spram3_data_in;
    logic [15:0] spram4_data_in;
    logic [15:0] spram1_data_out;
    logic [15:0] spram2_data_out;
    logic [15:0] spram3_data_out;
    logic [15:0] spram4_data_out;
    logic [13:0] sprite_spram_addr;
    logic [13:0] spram1_write_addr;
    logic [13:0] spram2_write_addr;
    logic [13:0] spram3_write_addr;
    logic [13:0] spram4_write_addr;
    assign spram1_write_addr = spi_spram_write_addr;
    assign spram2_write_addr = spi_spram_write_addr;
    assign spram3_write_addr = spi_spram_write_addr;
    assign spram4_write_addr = spi_spram_write_addr;

    assign spram1_data_in = spi_write_data;
    assign spram2_data_in = spi_write_data;
    assign spram3_data_in = spi_write_data;
    assign spram4_data_in = spi_write_data;

    always_comb begin
        case (spi_spram_nr_write_en)
            'd1: {spram1_we, spram2_we, spram3_we, spram4_we} = 4'b1000;
            'd2: {spram1_we, spram2_we, spram3_we, spram4_we} = 4'b0100;
            'd3: {spram1_we, spram2_we, spram3_we, spram4_we} = 4'b0010;
            'd4: {spram1_we, spram2_we, spram3_we, spram4_we} = 4'b0001;
            default: {spram1_we, spram2_we, spram3_we, spram4_we} = 4'b0000;
        endcase
    end

    SP256K spram1(
        .DI(spram1_data_in),
        .AD(spram1_we ? spram1_write_addr : (sprite_enable_r ? sprite_spram_addr : spram1_background_addr)),
        .MASKWE(4'b1111),
        .WE(spram1_we),
        .CS(1'b1),
        .CK(clk),
        .STDBY(1'b0),
        .SLEEP(1'b0),
        .PWROFF_N(1'b1),
        .DO(spram1_data_out));

    SP256K spram2(
        .DI(spram2_data_in),
        .AD(spram2_we ? spram2_write_addr : (sprite_enable_r ? sprite_spram_addr : '0)),
        .MASKWE(4'b1111),
        .WE(spram2_we),
        .CS(1'b1),
        .CK(clk),
        .STDBY(1'b0),
        .SLEEP(1'b0),
        .PWROFF_N(1'b1),
        .DO(spram2_data_out));

    SP256K spram3(
        .DI(spram3_data_in),
        .AD(spram3_we ? spram3_write_addr : (sprite_enable_r ? sprite_spram_addr : '0)),
        .MASKWE(4'b1111),
        .WE(spram3_we),
        .CS(1'b1),
        .CK(clk),
        .STDBY(1'b0),
        .SLEEP(1'b0),
        .PWROFF_N(1'b1),
        .DO(spram3_data_out));

    SP256K spram4(
        .DI(spram4_data_in),
        .AD(spram4_we ? spram4_write_addr : (sprite_enable_r ? sprite_spram_addr : '0)),
        .MASKWE(4'b1111),
        .WE(spram4_we),
        .CS(1'b1),
        .CK(clk),
        .STDBY(1'b0),
        .SLEEP(1'b0),
        .PWROFF_N(1'b1),
        .DO(spram4_data_out));


    // Background write
    logic [7:0] bg_lb_write_idx;
    always_ff @(posedge clk) begin
        bg_lb_write_en  <= copy_background;
        bg_lb_write_idx <= background_pixel;  // 1-cycle delayed background_pixel to match SPRAM latency
    end
    logic [7:0] bg_lb_write_data;
    assign bg_lb_write_data = bg_lb_write_idx[1] ? spram1_data_out[15:8] : spram1_data_out[7:0];

    // Sprite write
    logic spr_lb_write_en;
    logic [7:0] spr_lb_write_addr;
    logic [7:0] spr_lb_write_data;

    // muxing background and sprite signals
    logic lb_write_en;
    logic [7:0] lb_write_idx;
    logic [7:0] lb_write_data;

    assign lb_write_en = sprite_enable_r ? spr_lb_write_en : bg_lb_write_en;
    assign lb_write_idx = sprite_enable_r ? spr_lb_write_addr : bg_lb_write_idx;
    assign lb_write_data = sprite_enable_r ? spr_lb_write_data : bg_lb_write_data;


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


    logic [7:0]  atlas_read_addr, atlas_write_addr;
    logic [15:0] atlas_data_in, atlas_data_out;
    logic atlas_write_en;

    assign atlas_write_en = spi_ebr_nr_write_en != '0; // TODO change if using more than one EBR as an atlas
    assign atlas_write_addr = spi_ebr_write_addr;
    assign atlas_data_in = spi_write_data;

    sprite_atlas sprite_atlas_inst (.clk,
        .write_en (atlas_write_en),
        .read_index (atlas_read_addr),
        .write_index(atlas_write_addr),
        .data_in (atlas_data_in),
        .data_out (atlas_data_out));

    logic [1:0]  sprite_spram_idx;
    sprites_to_linebuffers sprites_to_lb_inst (.clk,
        .reset (sprite_reset_r),
        .enable (sprite_enable_r),
        .current_y_pos (next_y_sync),
        .atlas_data_out,
        .spram_data_out (sprite_spram_idx == 2'b00 ? spram1_data_out : 
                         sprite_spram_idx == 2'b01 ? spram2_data_out :
                         sprite_spram_idx == 2'b10 ? spram3_data_out : spram4_data_out),
        .atlas_read_addr,
        .current_sprite_spram_idx (sprite_spram_idx),
        .spram_fetch_sprite_px_addr (sprite_spram_addr),
        .line_buf_write_en (spr_lb_write_en),
        .line_buf_write_addr (spr_lb_write_addr),
        .line_buf_write_data (spr_lb_write_data),
        .done (sprite_done));

    // RANDOM TESTS

    assign testing_flag = lb_write_en;

endmodule

