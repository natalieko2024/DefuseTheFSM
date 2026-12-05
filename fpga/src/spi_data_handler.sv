module spi_data_handler(input logic clk, reset,
                        input logic sck, sdi, cs,
                        output logic display_configured);

    logic received_flag;
    logic sdo;
    logic [7:0] received_data;
    spi spi_peripheral(.clk, .reset, .sck, .sdi, .cs(~cs), .sdo, .received_flag, .received_data);

    always_ff @(posedge clk) begin // primitize SPI message handler
        if (reset) begin
            display_configured <= 1'b0;
        end else if (received_flag && received_data == 8'b01000001) begin
            display_configured <= 1'b1;
        end
        // need to expand this once we receive background from MCU
    end

endmodule
