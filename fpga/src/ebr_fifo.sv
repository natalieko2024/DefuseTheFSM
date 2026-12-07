// NOTE: NO GUARDS AGAINST READING AN EMPTY FIFO OR WRITING TO A FULL ONE

module ebr_fifo (input logic clk,
                 input logic reset,
                 input logic read_en,
                 input logic write_en,
                 input logic [7:0] write_data,
                 output logic [7:0] read_data,
                 output logic full,
                 output logic empty,
                 output logic [9:0] used_space);

    // Inferred EBR block
    logic [7:0] mem [511:0];

    logic [8:0] write_ptr;
    logic [8:0] read_ptr;

    assign full = (used_space == 10'h200);
    assign empty = (used_space == '0);

    always_ff @(posedge clk) begin
        if (write_en) begin
            mem[write_ptr] <= write_data;
        end
        if (read_en) begin
            read_data <= mem[read_ptr];
        end
    end

    // Pointer and occupancy counter management
    always_ff @(posedge clk) begin
        if (reset) begin
            write_ptr <= '0;
            read_ptr <= '0;
            used_space <= '0;
        end else begin
            if (write_en) write_ptr <= write_ptr + 1'b1;
            if (read_en)  read_ptr <= read_ptr + 1'b1;

            case ({write_en, read_en})
                2'b10:   used_space <= used_space + 1'b1;
                2'b01:   used_space <= used_space - 1'b1;
                default: used_space <= used_space;
            endcase
        end
    end

endmodule
