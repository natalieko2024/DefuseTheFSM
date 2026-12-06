// Comment to be made blah blah blah

module sprite_atlas(input logic clk, write_en,
                    input logic [7:0] read_index,
                    input logic [7:0] write_index,
                    input logic [15:0] data_in,
                    output logic [15:0] data_out);

    logic [15:0] sprite_information [255:0];

    initial begin
        $readmemb("../src/default_sprite_atlas.mem", sprite_information);
    end

    always_ff @(posedge clk) begin
        if (write_en) begin
            sprite_information[write_index] <= data_in;
        end else begin
            data_out <= sprite_information[read_index];
        end
    end

endmodule

