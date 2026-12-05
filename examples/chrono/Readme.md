Model of a (very) simple stop watch :
- event `h` gives seconds
- counting starts and stops at each occurence of event `startstop`

Note : this model cannot be compiled to VHDL, since the VHDL backend of the compiler does not support FSMs having more than one input event (here `h` and `startstop`).
