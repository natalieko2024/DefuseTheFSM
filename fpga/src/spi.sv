module spi(input logic clk, reset,
           input  logic sck, sdi, cs,
           output logic sdo,
           output logic received_flag,
           output  logic [7:0] received_data);

    // 3-FF synchronizer for edge detection on sck, 2-FF for cs and sdi
    logic [2:0] sck_sr;
    logic [1:0] cs_sr, sdi_sr;

    always_ff @(posedge clk) begin
        if (reset) begin
            sck_sr  <= 3'b000;
            cs_sr <= 2'b00;
            sdi_sr <= 2'b00;
        end else begin
            sck_sr  <= {sck_sr[1:0], sck};
            cs_sr <= {cs_sr[0], cs};
            sdi_sr <= {sdi_sr[0], sdi};
        end
    end

    // Edge detection and signal sync
    logic sck_posedge;
    logic cs_sync;
    logic sdi_sync;

    assign sck_posedge = (sck_sr[2:1] == 2'b01);
    assign cs_sync = cs_sr[1];
    assign sdi_sync = sdi_sr[1];

    logic [2:0] bit_count; // count SCK edges to determine which bit of the frame we're on
    logic [7:0] receive_sr; // shift register for receiving data

    always_ff @(posedge clk) begin
        if (reset) begin
            receive_sr <= 8'b0;
            bit_count <= 3'b0;
            received_data <= 8'b0;

        end else begin
            received_flag <= 1'b0; // Default: 1-cycle pulse

            if (!cs_sync) begin // if aborted mid-cycle
                bit_count <= 3'b0;
            end else if (sck_posedge) begin
                if (bit_count == 3'd7) begin
                    received_data <= {receive_sr[6:0], sdi_sync};
                    received_flag <= 1'b1;
                    bit_count <= 3'b0;
                end else begin
                    receive_sr <= {receive_sr[6:0], sdi_sync};
                    bit_count <= bit_count + 1'b1;
                end
            end
        end
    end

    // send nothing back
    assign sdo = 1'b0;

endmodule

