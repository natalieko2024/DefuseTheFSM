package HDL_parameters;

    localparam int HSYNC = 20; // DOTCLK used to be 10
    localparam int HBP = 22; // DOTCLK used to be 22
    localparam int HDAT = 240; // DOTCLK
    localparam int HFP = 10; // DOTCLK
    localparam int VSYNC = 2; // Lines
    localparam int VBP = 2; // Lines
    localparam int VDAT = 320; // Lines
    localparam int VFP = 4; // Lines

endpackage : HDL_parameters
