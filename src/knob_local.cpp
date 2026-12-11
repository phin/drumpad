#include <Arduino.h>

#include "knob.h"
#include "pins.h"

void knob::begin() { analogSetPinAttenuation(PIN_POT, ADC_11db); }  // full 0-3.3V swing on the wiper

int knob::counts() { return analogRead(PIN_POT); }
