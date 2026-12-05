module generate_startup_data(input logic clk, reset,
                             output logic spram1_we,
                             output logic [13:0] startup_addr,
                             output logic [15:0] startup_data);

    // make a navy blue rectangle and corner rectangles
    logic startup_done;
    assign spram1_we = !startup_done;
    assign startup_data = 16'h284B;

    always_ff @(posedge clk) begin
        if (reset) begin
            startup_addr <= 14'd0;
            startup_done <= 1'b0;
        end else if (!startup_done) begin
            if (startup_addr == 14'd0)
                startup_addr <= 1;
            else if (startup_addr == 14'd1)
                startup_addr <= 58;
            else if (startup_addr == 14'd58)
                startup_addr <= 59;
            else if (startup_addr == 14'd59)
                startup_addr <= 10176;
            else if (startup_addr == 14'd10176)
                startup_addr <= 10177;
            else if (startup_addr == 14'd10177)
                startup_addr <= 10234;
            else if (startup_addr == 14'd10234)
                startup_addr <= 10235;
            else if (startup_addr == 14'd10235)
                startup_addr <= 2600;
            else if (startup_addr < 14'd2604)
                startup_addr <= startup_addr + 1'b1;
            else if (startup_addr == 14'd2604)
                startup_addr <= 14'd2664;
            else if (startup_addr < 14'd2668)
                startup_addr <= startup_addr + 1'b1;
            else if (startup_addr == 14'd2668)
                startup_addr <= 14'd2728;
            else if (startup_addr < 14'd2732)
                startup_addr <= startup_addr + 1'b1;
            else if (startup_addr == 14'd2732)
                startup_done <= 1'b1;
        end
    end

endmodule
