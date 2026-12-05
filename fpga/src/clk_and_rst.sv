module clk_and_rst(output logic clk,
                   output logic reset);

    // GLOBAL CLOCK
    logic int_osc; // 48MHz Clock
    HSOSC #(.CLKHF_DIV("0b00")) hf_osc(.CLKHFPU(1'b1), .CLKHFEN(1'b1), .CLKHF(int_osc));
    assign clk = int_osc;

    // RESET SIGNAL GENERATION
    (* syn_preserve = 1 *) // stop radiant from optimizing shit away
    logic [3:0] pwr_on_reset_sreg = 4'b0;
    always_ff @(posedge int_osc)
        pwr_on_reset_sreg <= {pwr_on_reset_sreg[2:0], 1'b1};
    assign reset = ~pwr_on_reset_sreg[3];

endmodule
