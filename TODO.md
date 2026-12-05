* GENERAL

* GUI

* BUILD

* TOOLS

* DOC

* RFSM (open points of the compiler, seen when adding sized ints to Grasp; the other ones are fixed in rfsmc 2.3.2)
- negative bounds (`int<-5:9>`) are a syntax error : accept them if signed ranges are wanted
- semantics of sized ints : the simulator neither wraps `int<n>` values nor checks the bounds of `int<min:max>` values,
  whereas the VHDL code does (or not, depending on `-vhdl_numeric_std`) : see the rfsm `TODO.md`
- state valuations only accept scalar constants : a cast (`o=3::int<4>`) is a syntax error (see the rfsm `TODO.md`)
