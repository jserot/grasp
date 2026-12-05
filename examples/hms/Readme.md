A simple hour-minute-second clock model as three concurrent automatons.
To ease visualization, minutes are here assumed to have 4 seconds and hours 5 minutes.

Note : this model cannot be compiled to VHDL, since the VHDL backend of the compiler does not support shared events (here `m` and `h`, used to synchronize the automatons).
