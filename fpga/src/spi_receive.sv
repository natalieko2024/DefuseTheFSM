module spi_receive(input  logic sck, 
                input  logic sdi,
                output logic sdo,
                input  logic cs,
                output logic display_configured);

    logic [7:0] storage;

    // store 8 bits of data (1 packet) on each rising edge of sck while cs is low
    always_ff @(posedge sck)
        if (!cs) storage <= {storage[6:0], sdi};

    // cs = 1 after message sent
    always_ff @(posedge cs)
        display_configured <= (storage == 8'b01000001); // display is configured

    assign sdo = 1'b0; // send nothing back
endmodule