#pragma once
// EC11 thumb wheel on IO17 (A) / IO18 (B), common pin C to GND, internal pull-ups.
// Interrupt-driven quadrature decoder with a state table; bounces give +1/-1 that cancel out.

void encoder_init();
// Number of whole detents since the last call (positive = clockwise, seen from the front).
int encoder_take();
