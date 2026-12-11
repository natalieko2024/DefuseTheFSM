// Comment to be made blah blah blah

module line_buffer(input logic clk, write_en,
                   input logic [7:0] read_index,
                   input logic [7:0] write_index,
                   input logic [7:0] data_in,
                   output logic [7:0] data_out);

    logic [7:0] display_line [239:0];

    initial begin
        for (int i = 0; i < 240; i++) begin : init
            // color ramp #5555FF #55FF55 #55FFFF #FF5555 #FF55FF #FFFF55
            //display_line[i]  = ((i/4) % 6) + 9; 
            display_line[i]  = 8'h0D; 
        end
    end

    always_ff @(posedge clk) begin
        if (write_en) begin
            display_line[write_index] <= data_in;
        end else begin
            data_out <= display_line[read_index];
        end
    end

endmodule
