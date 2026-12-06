module sprites_to_linebuffers(input logic clk, reset, enable,
                              input logic [8:0] current_y_pos,
                              input logic [15:0] atlas_data_out,
                              input logic [15:0] spram_data_out,
                              output logic [7:0] atlas_read_addr,
                              output logic [1:0] current_sprite_spram_idx, // Selects which of the 4 SPRAMs in top module
                              output logic [13:0] spram_fetch_sprite_px_addr, // 14-bit read address to top-level SPRAM
                              output logic line_buf_write_en,
                              output logic [7:0] line_buf_write_addr,
                              output logic [7:0] line_buf_write_data,
                              output logic done);

    typedef enum logic [3:0] {
        LOAD_HEADER_WORD_PREFETCH,
        LOAD_HEADER_WORD,
        FIND_NEXT_ACTIVE_SPRITE,
        GOTO_FIND_NEXT_ACTIVE_SPRITE,
        GOTO_LOAD_HEADER_WORD_PREFETCH,
        HANDLE_VISIBLE_SPRITE_PREFETCH,
        HANDLE_VISIBLE_SPRITE_A,
        HANDLE_VISIBLE_SPRITE_B,
        HANDLE_VISIBLE_SPRITE_C,
        HANDLE_VISIBLE_SPRITE_D,
        FETCH_DPX_FROM_SPRAM,
        LATCH_DPX_FROM_SPRAM,
        POSTLATCH_DPX_FROM_SPRAM,
        COPY_DPX_FROM_SPRAM,
        NEXT_SPRAM_WORD
    } state_t;

    state_t state;

    // Header
    logic [1:0] header_word_select;
    logic [7:0] sprite_offset_addr;
    logic [15:0] header_idx_w; // current word of EBR header containing which sprites are active

    logic [8:0] current_sprite_y_pos;
    logic [2:0] current_sprite_scale;
    logic [8:0] current_sprite_height;
    logic [8:0] scaled_sprite_height;
    logic [7:0] current_sprite_width;
    logic [7:0] current_sprite_x_pos;
    logic [13:0] current_sprite_spram_start_addr;
    logic [8:0] scaled_delta_y_pos;

    // Writing to SPRAM variables
    logic [13:0] spram_height_offset;
    logic [13:0] spram_fetch_sprite_px_end_addr;
    logic [7:0] current_low_px, current_high_px;
    logic [7:0] scanline_x_position;
    logic px_sel;
    logic [7:0] scale_repeat_count;
    logic [7:0] active_px;

    assign active_px = px_sel ? current_high_px : current_low_px;

    always_ff @(posedge clk) begin
        if (reset) begin // figure out which values propagate and therefore don't need reset logic TODO
            state <= LOAD_HEADER_WORD_PREFETCH;
            header_word_select <= 2'b00;
            atlas_read_addr <= 8'd0;
            header_idx_w <= 16'd0;
            sprite_offset_addr <= 8'd0;
            current_sprite_y_pos <= 9'd0;
            scaled_delta_y_pos <= 9'b0;
            current_sprite_scale <= 3'd0;
            current_sprite_height <= 9'd0;
            current_sprite_width <= 8'd0;
            current_sprite_x_pos <= 8'd0;
            current_sprite_spram_idx <= 2'd0;
            current_sprite_spram_start_addr <= 14'd0;
            spram_height_offset <= 14'd0;
            spram_fetch_sprite_px_addr <= 14'd0;
            spram_fetch_sprite_px_end_addr <= 14'd0;
            current_low_px <= 8'd0;
            current_high_px <= 8'd0;
            scanline_x_position <= 8'd0;
            px_sel <= 1'b0;
            scale_repeat_count <= 8'd0;
            line_buf_write_en <= 1'b0;
            line_buf_write_addr <= 8'd0;
            line_buf_write_data <= 8'd0;
            done <= 1'b0;
        end else if (enable) begin
            case (state)
                LOAD_HEADER_WORD_PREFETCH: begin
                    atlas_read_addr <= {6'b0, header_word_select};
                    state <= LOAD_HEADER_WORD;
                end
                LOAD_HEADER_WORD: begin
                    header_idx_w <= atlas_data_out;
                    sprite_offset_addr <= {header_word_select, 6'b0} + 8'd4;
                    state <= FIND_NEXT_ACTIVE_SPRITE;
                end
                FIND_NEXT_ACTIVE_SPRITE: begin
                    if (header_idx_w == 16'h00) begin
                        state <= GOTO_LOAD_HEADER_WORD_PREFETCH;
                    end else if (header_idx_w[15] == 1'b1) begin
                        // there is something there, go fetch!
                        atlas_read_addr <= sprite_offset_addr;
                        state <= HANDLE_VISIBLE_SPRITE_PREFETCH;
                    end else begin
                        header_idx_w <= {header_idx_w[14:0], 1'b0};
                        sprite_offset_addr <= sprite_offset_addr + 4;
                    end
                end
                GOTO_FIND_NEXT_ACTIVE_SPRITE: begin
                    header_idx_w <= {header_idx_w[14:0], 1'b0};
                    sprite_offset_addr <= sprite_offset_addr + 4;
                    state <= FIND_NEXT_ACTIVE_SPRITE;
                end
                GOTO_LOAD_HEADER_WORD_PREFETCH: begin
                    if (header_word_select == 2'b11) begin
                        done <= 1;
                    end else begin
                        header_word_select <= header_word_select + 1;
                        state <= LOAD_HEADER_WORD_PREFETCH;
                    end
                end
                HANDLE_VISIBLE_SPRITE_PREFETCH: begin // TODO figure out why adding this fixed stuff vs just incrementing earlier
                    atlas_read_addr <= atlas_read_addr + 8'd1; // Pre-increment for word 1
                    state <= HANDLE_VISIBLE_SPRITE_A;
                end
                HANDLE_VISIBLE_SPRITE_A: begin
                    current_sprite_y_pos <= atlas_data_out[8:0];
                    atlas_read_addr <= atlas_read_addr + 1;
                    state <= HANDLE_VISIBLE_SPRITE_B;
                end
                HANDLE_VISIBLE_SPRITE_B: begin
                    if (current_sprite_y_pos > current_y_pos) begin
                        state <= GOTO_FIND_NEXT_ACTIVE_SPRITE;
                    end else begin
                        {current_sprite_scale, current_sprite_height} <= {atlas_data_out[15:13], atlas_data_out[8:0]};
                        scaled_sprite_height <= atlas_data_out[8:0] << atlas_data_out[15:13]; // Added due to timing
                        atlas_read_addr <= atlas_read_addr + 1;
                        state <= HANDLE_VISIBLE_SPRITE_C;
                    end
                end
                HANDLE_VISIBLE_SPRITE_C: begin
                    if (scaled_sprite_height + current_sprite_y_pos <= current_y_pos) begin
                         // TODO widen operands if causing problems in if statement
                         // TODO check why this above has to be <= and not < (edge case top pixel stuff)
                        state <= GOTO_FIND_NEXT_ACTIVE_SPRITE;
                    end else begin
                        {current_sprite_width, current_sprite_x_pos} <= {atlas_data_out[15:8], atlas_data_out[7:0]};
                        atlas_read_addr <= atlas_read_addr + 1;
                        scaled_delta_y_pos <= ((current_y_pos - current_sprite_y_pos) >> current_sprite_scale);
                        // here (above) to avoid timing issues with DSP block
                        state <= HANDLE_VISIBLE_SPRITE_D;
                    end
                end
                HANDLE_VISIBLE_SPRITE_D: begin
                    // make sure that this is inferred as a DSP block
                    spram_height_offset <= scaled_delta_y_pos * {1'b0, current_sprite_width[7:1]};
                    {current_sprite_spram_idx, current_sprite_spram_start_addr} <= {atlas_data_out[15:14], atlas_data_out[13:0]};
                    state <= FETCH_DPX_FROM_SPRAM;
                end
                FETCH_DPX_FROM_SPRAM: begin
                    spram_fetch_sprite_px_addr <= current_sprite_spram_start_addr + spram_height_offset;
                    spram_fetch_sprite_px_end_addr <= current_sprite_spram_start_addr + {1'b0, current_sprite_width[7:1]} + spram_height_offset;
                    // the >> 1 is due to the memory address containing 2 pixels
                    scanline_x_position <= current_sprite_x_pos;
                    state <= LATCH_DPX_FROM_SPRAM; // delay 1 cycle for SPRAM read
                end
                LATCH_DPX_FROM_SPRAM: begin
                    px_sel <= 1'b0;
                    scale_repeat_count <= 8'd0;
                    state <= POSTLATCH_DPX_FROM_SPRAM;
                end
                POSTLATCH_DPX_FROM_SPRAM: begin
                    {current_low_px, current_high_px} <= {spram_data_out[15:8], spram_data_out[7:0]};
                    state <= COPY_DPX_FROM_SPRAM;
                end
                COPY_DPX_FROM_SPRAM: begin
                    if (active_px != 8'hFF) begin
                        line_buf_write_en <= 1'b1;
                        line_buf_write_addr <= scanline_x_position;
                        line_buf_write_data <= active_px;
                    end else begin
                        line_buf_write_en <= 1'b0;
                        // don't write if pixel is transparent
                    end

                    scanline_x_position <= scanline_x_position + 8'd1;

                    // has the current pixel been repeated enough for scale parameter?
                    if (scale_repeat_count == ((8'd1 << current_sprite_scale) - 8'd1)) begin
                        scale_repeat_count <= 8'd0;

                        if (px_sel == 1'b0) begin
                            px_sel <= 1'b1;
                        end else begin
                            state  <= NEXT_SPRAM_WORD;
                        end
                    end else begin
                        scale_repeat_count <= scale_repeat_count + 8'd1;
                    end
                end
                NEXT_SPRAM_WORD: begin
                    line_buf_write_en    <= 1'b0;
                    if (spram_fetch_sprite_px_addr < spram_fetch_sprite_px_end_addr - 1) begin
                        spram_fetch_sprite_px_addr <= spram_fetch_sprite_px_addr + 1;
                        state <= LATCH_DPX_FROM_SPRAM; // Fetch next 2 pixels
                    end else begin
                        state <= GOTO_FIND_NEXT_ACTIVE_SPRITE;
                    end
                end
                default: state <= LOAD_HEADER_WORD_PREFETCH;
            endcase
        end
    end

endmodule
