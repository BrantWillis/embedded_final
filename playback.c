// DAC - Play Speaker (Nov 18) — playback, student starter
// Plays your ADC - Record Microphone recording (12-bit samples, 8 kS/s)
// out of PA15 through the DAC12 and the amplified speaker, forward or backward.
//
// Your work (see the handout):
//   1. In main.c: configure DAC0 with a DAC_Config (see DAC.h) and call InitializeDAC().
//   2. Write PlayDAC().
//   3. Write the FIFO-refill interrupt callback.
//   4. Write PlayDACReversed().
//   5. In main.c: the S2 playback logic (forward first after each recording).

/*#include <ti/devices/msp/msp.h>

#include "../LP_MSPM0G3507/DAC.h"
#include "../LP_MSPM0G3507/mspm0g350x_int.h"
#include "playback.h"

// Playback state: buffer streamed one sample per FIFO interrupt.
// PlayStep is +1 to play forward and -1 to play backward.
static const uint16_t * volatile PlaySamples = 0;
static volatile int32_t PlayIndex = 0;
static volatile int32_t PlayStep = 1;
static volatile uint32_t PlayRemaining = 0;
static volatile uint32_t PlayBusy = 0;

static void DACFifoRefill(void *CallbackObject);

// Overrides the weak Dac0 callback in mspm0g350x_int.c so
// DAC0_IRQHandler dispatches here.
Callback_s Dac0 = {(void *) 0, DACFifoRefill};

void PlayDAC(const uint16_t *samples, uint32_t count)
{
    // TODO: remember the buffer, start at its first sample, step forward,
    // and set the number of samples left. Set PlayBusy LAST: the FIFO
    // interrupt starts streaming as soon as it sees PlayBusy = 1.
    PlaySamples = samples;
    PlayRemaining = count;
    PlayStep = 1;
    PlayIndex = 0;
    
    PlayBusy = 1;
}

void PlayDACReversed(const uint16_t *samples, uint32_t count)
{
    // TODO: same as PlayDAC(), but start at the LAST sample and
    // step backward. If your callback uses PlayIndex, PlayStep and
    // PlayRemaining, it needs no change at all.
    PlaySamples = samples;
    PlayRemaining = count;
    PlayStep = -1;
    PlayIndex = count - 1;

    PlayBusy = 1;
}

uint32_t DACPlaybackBusy(void)
{
    return PlayBusy;
}

// Called from DAC0_IRQHandler when the FIFO is half empty:
// push the next recorded sample, or hold mid-scale when idle.
static void DACFifoRefill(void *CallbackObject)
{
    // IIDX names the pending interrupt; reading it also clears that flag.
    switch (DAC0->CPU_INT.IIDX) {
        case DAC12_CPU_INT_IIDX_STAT_FIFO1B2IFG:   // FIFO half empty
            // TODO: if a buffer is playing, send its next sample with
            // WriteDAC(), move PlayIndex by PlayStep, count down
            // PlayRemaining, and clear PlayBusy after the last sample.
            // Otherwise send DAC_MIDSCALE (silence).
            if(PlayBusy) {
                WriteDAC(DAC0, PlaySamples[PlayIndex]);
                PlayIndex += PlayStep;
                PlayRemaining -= 1;
                if(PlayRemaining == 0) PlayBusy = 0;
            }
            else {
                WriteDAC(DAC0, DAC_MIDSCALE);
            }
            break;
        default:
            break;
    }
}
*/