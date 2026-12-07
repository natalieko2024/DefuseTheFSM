// fuck the FIFO for now

module spi_data_handler(input logic clk, reset,
                        input logic sck, sdi, cs,
                        output logic display_configured,
                        output logic [4:0] ebr_nr_write_en, // make wider in future
                        output logic [7:0] ebr_write_addr,
                        output logic [2:0] spram_nr_write_en,
                        output logic [13:0] spram_write_addr,
                        output logic [15:0] write_data);

    logic received_flag;
    logic is_header;
    logic sdo;
    logic [7:0] received_data;
    logic [1:0] num_addr_bytes;
    logic write_to_ebr_nr; // this is for later if writing to multiple EBR's TODO
    logic [2:0] write_to_spram_nr;
    logic data_high;
    logic cs_active;


    spi spi_peripheral(.clk, .reset, .sck, .sdi, .cs(~cs), .sdo, .received_flag, .is_header, .received_data, .cs_active);

    always_ff @(posedge clk) begin // primitize SPI message handler
        ebr_nr_write_en <= 'b0; // default values
        spram_nr_write_en <= 'b0;

        if (reset) begin
            display_configured <= 1'b0;
            data_high <= 1'b1;
            write_to_ebr_nr <= 1'b0;
            write_to_spram_nr <= '0;
            num_addr_bytes <= 2'd0;
        end else if (!cs_active) begin
            // Clear transaction state whenever CS is deasserted
            data_high          <= 1'b1;
            write_to_ebr_nr    <= 1'b0;
            write_to_spram_nr  <= '0;
            num_addr_bytes     <= 2'd0;
        end else if (received_flag) begin
            if (is_header) begin
                data_high <= 1'b1;
                write_to_ebr_nr <= 1'b0;
                write_to_spram_nr <= '0;
                num_addr_bytes <= 2'd0; // TODO double-check these preliminary pieces
                if (received_data == 8'b01000001) begin // special command
                    display_configured <= 1'b1;
                end else if (received_data[6] == 1'b0) begin // write to memory block
                    // code
                    if (received_data[5]) begin // spram
                        num_addr_bytes <= 2'd2;
                        write_to_spram_nr <= received_data[4:0] + 1'b1; // start at 1, 0 is inactive
                        write_to_ebr_nr <= 1'b0;
                    end else begin // EBR
                        num_addr_bytes <= 2'd1;
                        write_to_ebr_nr <= 1'b1;
                        // assume that every write to EBR is just to the sprite atlas, ignore for now
                        write_to_spram_nr <= 'b0;
                    end
                end
            end else if (write_to_ebr_nr != '0 || write_to_spram_nr != '0) begin // handle the actual data based on message length count
                if (write_to_ebr_nr != 'd0 && num_addr_bytes == 1) begin // copy destination address
                    ebr_write_addr <= received_data;
                    num_addr_bytes <= 2'd0;
                end else if (write_to_spram_nr != 'd0 && num_addr_bytes == 2) begin
                    spram_write_addr[13:8] <= received_data[5:0];
                    num_addr_bytes <= 2'd1;
                end else if (write_to_spram_nr != 'd0 && num_addr_bytes == 1) begin
                    spram_write_addr[7:0] <= received_data;
                    num_addr_bytes <= 2'd0;
                end else begin // copy the actual data
                    if (data_high == 'b1) begin
                        write_data[15:8] <= received_data;
                        data_high <= 'b0;
                        ebr_nr_write_en <= 'b0;
                        spram_nr_write_en <= 'b0;
                    end else begin
                        write_data[7:0] <= received_data;
                        data_high <= 'b1;
                        ebr_nr_write_en <= write_to_ebr_nr;
                        spram_nr_write_en <= write_to_spram_nr; // delay the write signals by 1 clk
                    end
                    // just copy feckin data
                    // now can actually latch the stuff
                    //
                    // need to increment address
                end
            end
        end 
        // Increment address on the clock cycle AFTER the write strobe fires
        if (ebr_nr_write_en != '0) begin
            ebr_write_addr <= ebr_write_addr + 1'b1;
        end
        if (spram_nr_write_en != '0) begin
            spram_write_addr <= spram_write_addr + 1'b1;
        end
    end

    // everything here when written needs to be latched for exactly one clock cycle

endmodule

