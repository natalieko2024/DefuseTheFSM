#!/bin/sh
cd "$(dirname "$0")" || exit 1

# Commands Below

cd ../
verilator --cc --exe --build -j 0 \
  --vpi \
  --trace-fst \
  --top-module top \
  --trace-max-array 32768 \
  --trace-max-width 65536 \
  -Mdir sim/obj_dir \
  sim/verilator.vlt \
  sim/sim_primitives.sv \
  src/top.sv \
  src/display_output.sv \
  src/spi.sv \
  src/spi_data_handler.sv \
  src/counter.sv \
  src/line_buffer.sv \
  src/palette_decoder.sv \
  src/HDL_parameters.sv \
  src/clk_and_rst.sv \
  src/sprites_to_linebuffers.sv\
  src/background_to_linebuffers.sv\
  src/sprite_atlas.sv\
  sim/tb_display_tests.cpp

cd sim
./obj_dir/Vtop +MEM_FILE=spram_init.mem
