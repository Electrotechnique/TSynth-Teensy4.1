#ifndef TSYNTH_POTFILTER_H
#define TSYNTH_POTFILTER_H

#include <stdint.h>

// Software filtering for the panel pots, for early PCBs that have no RC filters on the pots.
// Each pot has two stages:
//
//  1. Smoothing: an exponential moving average of its 12-bit ADC readings, which reduces
//     the noise before the reading is turned into a value.
//  2. Hysteresis: the value (0-127, or 0-255 for cutoff) only changes when the smoothed
//     reading goes past the edge of the current step by POT_HYSTERESIS percent of a step.
//     Noise near a step boundary can't flick the value back and forth, but turning the
//     knob still changes it one step at a time. Turning back the other way has to cover
//     the hysteresis on both sides before the value changes again.
//
// The lowest and highest values have no hysteresis on the way in, so they are reached at
// the same knob positions as before.

#define POT_ADC_MAX 4095 // 12-bit ADC

// Weight of each new reading in the average is 1/2^POT_SMOOTHING:
// 0 = off, 1 = 1/2, 2 = 1/4, 3 = 1/8. Higher is smoother but the knob responds more slowly.
#ifndef POT_SMOOTHING
#define POT_SMOOTHING 2
#endif

// How far past a step's edge (percent of a step, 0-100) the reading must go to change value.
// 50 means the smoothed noise must be over half a step to change the value.
#ifndef POT_HYSTERESIS
#define POT_HYSTERESIS 50
#endif

#define POT_SHIFT_128 5 // 12-bit reading to 0-127
#define POT_SHIFT_256 4 // 12-bit reading to 0-255

struct PotFilter
{
  int32_t acc = 0;    // smoothed reading, x16 for precision
  int16_t value = -1; // current value, -1 until the first reading
};

// The next reading sets the value straight away, whatever it is
inline void potFilterReset(PotFilter &p) { p.value = -1; }

// Adds a reading. Returns true when the pot's value has changed; the new value is p.value.
// raw: 12-bit ADC reading. shift: POT_SHIFT_128 or POT_SHIFT_256.
inline bool potFilterUpdate(PotFilter &p, int raw, uint8_t shift)
{
  if (raw < 0 || raw > POT_ADC_MAX)
    return false; // ADC error

  const int32_t x = (int32_t)raw << 4;
  if (p.value < 0)
    p.acc = x; // first reading: start the average here rather than ramping up from zero
  else
    p.acc += (x - p.acc) >> POT_SMOOTHING;

  const int32_t reading = (p.acc + 8) >> 4; // smoothed 12-bit reading
  const int32_t step = 1 << shift;
  const int32_t maxValue = POT_ADC_MAX >> shift;

  if (p.value >= 0)
  {
    const int32_t hyst = (step * POT_HYSTERESIS) / 100;
    int32_t up = (p.value + 1) * step + hyst; // reading needed to go up
    int32_t down = p.value * step - hyst;     // reading below which it goes down
    if (up > maxValue * step)
      up = maxValue * step; // top value is reachable without hysteresis
    if (down < step)
      down = step; // as is the bottom value
    if (reading < up && reading >= down)
      return false;
  }

  int32_t v = reading >> shift;
  if (v > maxValue)
    v = maxValue;
  if (v == p.value)
    return false;
  p.value = (int16_t)v;
  return true;
}

#endif
