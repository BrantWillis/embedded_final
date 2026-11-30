#ifndef PLAYBACK_H_
#define PLAYBACK_H_

#include <stdint.h>

/*
 * Plays a buffer of 12-bit samples on DAC0, forward or backward, one sample
 * per DAC FIFO interrupt. Call InitializeDAC() (DAC.h) once before playing.
 * The FIFO-refill callback is the Dac0 callback in playback.c.
 */

/*
 * @brief Start playing a buffer of 12-bit samples (0 to 4095) at the
 *        DAC's configured rate. Returns immediately; the FIFO interrupt
 *        streams the samples. Call only while idle. DACPlaybackBusy()
 *        returns 0 once the last sample is queued; the output then
 *        returns to mid-scale.
 * @param samples: pointer to the sample buffer (must stay valid while playing)
 * @param count: number of samples in the buffer
 * @return none
 */
void PlayDAC(const uint16_t *samples, uint32_t count);

/*
 * @brief Same as PlayDAC(), but plays the buffer backward:
 *        from its last sample to its first.
 */
void PlayDACReversed(const uint16_t *samples, uint32_t count);

/*
 * @brief Check whether a buffer is still playing.
 * @return 1 while a buffer is playing, 0 when idle or finished.
 */
uint32_t DACPlaybackBusy(void);

#endif /* PLAYBACK_H_ */
