# About

This simulates a two-level cache memory hierarchy in C. The hierarchy consists of a translation lookaside buffer (TLB),
a page table, an L1 cache, and an L2 cache. Physical memory and disk are not implemented. The program reads from a config
file for the simulation configurations and then a log of traces from STDIN. The simulation then prints statistics of the run.

# How to Run

To run the simulation, compile `memory.c` and `config.c` together into an executable. Then, just run the executable.
The simulation configurations are explicitly read from the `trace.config` file, so adjust that as needed before running. 
The file `trace.dat` contains an example trace log. Traces must follow that format exactly. Files can be redirected to 
the input for the executable.