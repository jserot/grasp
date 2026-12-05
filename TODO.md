* GENERAL

* GUI

* BUILD

* TOOLS

* DOC

* RFSM (changes to be made in the compiler, seen when adding sized ints to Grasp)
- server mode : the context of the checked fragments (guards, actions, valuations) only accepts basic type names
  (`mk_basic_type_expr` in `src/guests/std/lib/syntax.ml`) : `int<3>` gives `Illegal_type`. Parse full type
  expressions (`int<8>`, `int<0:9>`), so that size mismatches are reported while editing. Grasp currently sends
  `int` instead (see `Fragment::mapToJsonArray`, `src/fragment.cpp`) : to be removed then
- size annotations : `int<0>` and `int<9:0>` are accepted; reject them (size >= 1, min <= max). Negative bounds
  (`int<-5:9>`) are a syntax error : accept them if signed ranges are wanted
- VHDL backend : `int<min:max>` is translated as `integer` (with or without `-vhdl_numeric_std`) : use
  `integer range min to max`. Without `-vhdl_numeric_std`, `int<n>` is also translated as `integer` (size and
  wrap-around lost) : document it, or use `unsigned(n-1 downto 0)` for sized ints
- VCD traces : plain `int`s are dumped on 8 bits (`$var wire 8`, two's complement) : larger values truncated ? (to
  be checked). `int<min:max>` are also dumped on 8 bits whatever the range : compute the width from the type
- server mode : a failed compilation only reports the raw exception (`Printexc.to_string`, `src/host/lib/compiler.ml`),
  for ex. `Std.Typing.Type_conflict(_,_,_)`, without location. Format it as in command-line mode (`Error.handle`).
  Grasp currently runs the compiler from the command line to get this message (see
  `MainWindow::detailedCompileError`)
