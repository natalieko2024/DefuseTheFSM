// Behavioral simulation stubs for Lattice iCE40UP5K primitives
// Exclude this file from Lattice Radiant synthesis.

module HSOSC #(
    parameter string CLKHF_DIV = "0b00"
)(
    input  logic CLKHFPU,
    input  logic CLKHFEN,
    output logic CLKHF
);
    // Driven directly by the C++ testbench (exposed via verilator.vlt)
    logic sim_clk = 1'b0;
    assign CLKHF = (CLKHFPU && CLKHFEN) ? sim_clk : 1'b0;
endmodule

module SP256K (
    input  logic [15:0] DI,
    input  logic [13:0] AD,
    input  logic [3:0]  MASKWE,
    input  logic        WE,
    input  logic        CS,
    input  logic        CK,
    input  logic        STDBY,
    input  logic        SLEEP,
    input  logic        PWROFF_N,
    output logic [15:0] DO
);
    // 16,384 x 16-bit (256 Kbit) single-port SRAM
    logic [15:0] mem [0:16383] /*verilator public_flat_rw*/;

    initial begin
        string mem_file;
        // Zero-initialize first to avoid uninitialized garbage
        for (int i = 0; i < 16384; i++) begin
            mem[i] = 16'h0000;
        end

        if ($value$plusargs("MEM_FILE=%s", mem_file)) begin
            $display("[SP256K] Loading SPRAM from %s", mem_file);
            $readmemh(mem_file, mem);
        end else begin
            $display("[SP256K] No +MEM_FILE specified; trying default spram_init.mem");
            $readmemh("spram_init.mem", mem);
        end
    end

    always_ff @(posedge CK) begin
        if (CS && PWROFF_N && !STDBY && !SLEEP) begin
            if (WE) begin
                if (MASKWE[0]) mem[AD][3:0]   <= DI[3:0];
                if (MASKWE[1]) mem[AD][7:4]   <= DI[7:4];
                if (MASKWE[2]) mem[AD][11:8]  <= DI[11:8];
                if (MASKWE[3]) mem[AD][15:12] <= DI[15:12];
            end
            DO <= mem[AD]; // 1-cycle synchronous read latency
        end
    end
endmodule
