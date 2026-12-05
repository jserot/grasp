Simplified model of a mouse controler
- emits `DoubleClic` is `Clic` occurs and re-occurs before `d` periods of `clk` elapse
- emits `SimpleClic` otherwise
Instanciated here with `d=5`

Note : this model cannot be compiled to VHDL, since the VHDL backend of the compiler does not support FSMs having more than one input event (here `clk` and `clic`).
