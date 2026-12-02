#include <ti/devices/msp/msp.h>

//button interrupts (placed here to not have to resubmit MKII.h)
#define BP_S1_POL_RISING ((uint32_t) (GPIO_POL_RISING << (2*(BP_S1_PIN))))
#define BP_S1_POL_FALLING ((uint32_t) (GPIO_POL_FALLING << (2*(BP_S1_PIN))))
#define BP_S1_INTERRUPT GPIOA_INT_IRQn

#define BP_S2_POL_RISING ((uint32_t) (GPIO_POL_RISING << (2*(BP_S2_PIN))))
#define BP_S2_POL_FALLING ((uint32_t) (GPIO_POL_FALLING << (2*(BP_S2_PIN))))
#define BP_S2_INTERRUPT GPIOA_INT_IRQn

#define PROJECT_CLOCK_FREQUENCY 32000000
#define PROJECT_ONE_MICROSECOND_DELAY 32
#define PROJECT_ONE_MILLISECOND_DELAY 32000

#define FALSE 0
#define TRUE 1

#include "../LP_MSPM0G3507/bsp.h"
#include "../LP_MSPM0G3507/timer.h"
#include "../LP_MSPM0G3507/mspm0g350x_int.h"
#include "FSM.h"
#include "tone_pitch.h"
#include "../LP_MSPM0G3507/MKII.h"
#include "music.h"
#include "song_lib.h"
#include "../LP_MSPM0G3507/LCD.h"
#include "../LP_MSPM0G3507/ADC.h"
#include "../LP_MSPM0G3507/DAC.h"

#include <stdio.h>
#include <math.h>
#include <stdint.h>

#define SAMPLE_RATE  8000       // sample rate (Hz)
#define LUT_SIZE 1024  // lookup table size
#define LUT_SHIFT 10 // log_10(LUT_SIZE)

int16_t LUT[LUT_SIZE];      // our sine wave LUT

//keeping track of frequency for phase accumulation and DAC playback
int16_t delta = 169;
int16_t f = 0;
volatile int16_t phase_accum = 0;

// Function prototypes
FSMState NextStateDiagram(void *FSM);

static void DACFifoRefill(void *CallbackObject);

// Overrides the weak Dac0 callback in mspm0g350x_int.c so
// DAC0_IRQHandler dispatches here.
Callback_s Dac0 = {(void *) 0, DACFifoRefill};

const Song MaryHadALittleLambSong = {
    .notes = MaryHadALittleLamb,
    .length = 26,
    .name = "Mary Had a Little Lamb"
};

const Song HappyBirthdaySong = {
    .notes = HappyBirthday,
    .length = 25,
    .name = "Happy Birthday      "
};

const Song MyFavoriteThingsSong = {
    .notes = MyFavoriteThings,
    .length = 42,
    .name = "My Favorite Things  "
};

const Song SongLibrary[] = {MyFavoriteThingsSong, MaryHadALittleLambSong, HappyBirthdaySong};
int library_size = 3;

volatile int refresh_flag = FALSE;

// Global variable for Timer G8 interrupt callback function.
void TimerG8CallbackFunction(void *CallbackObject);
Callback_s TimerG8 = {(void *) 0,TimerG8CallbackFunction};

void Group1CallbackFunction(void *CallbackObject);

uint32_t ConvertFrequency(uint32_t NoteFrequency);

// Boolean structure to determine if pushbutton has been pushed.
typedef struct {
    uint32_t S1;
    uint32_t S2;
} Pushed;

// Global variables
Callback_s Group1 = {(void *) 0,Group1CallbackFunction};

// Global variables for timer configurations.
// Timer 8 used for time delay and joystick read.
Timer_ClockConfig TimerG8ClockConfig =
{
 .clockSel = GPTIMER_CLKSEL_BUSCLK_SEL_ENABLE,
 .divideRatio = GPTIMER_CLKDIV_RATIO_DIV_BY_1,
 .prescale = 255
};
Timer_TimerConfig TimerG8TimerConfig =
{
 .period = 1953,
 .timerMode = (GPTIMER_CTRCTL_CM_DOWN | GPTIMER_CTRCTL_REPEAT_REPEAT_1)
};
Timer_InterruptConfig TimerG8InterruptConfig = 
{
    .imask = GPTIMER_CPU_INT_IMASK_Z_SET,
    .IRQnum = TIMG8_INT_IRQn,
    .priority = 2
};

DAC_Config SpeakerDACConfig =
{
    .sampleRate = 8000,
    .reference = ADCVREF_VDDA
};

ADC_Config JoystickADCConfig = {
    .channel = 2,
    .ClockFrequency = PROJECT_CLOCK_FREQUENCY,
    .reference = ADCVREF_VDDA
};

int main (void) {
    //lookup table generation
    for (int i = 0; i < LUT_SIZE; i++) {
        LUT[i] = (int16_t)(2047.0f * sinf(2.0f * (float)M_PI * i / LUT_SIZE));
    }

    FSMType Buzzer_Pushbutton_FSM = {
        .Input1 = INACTIVE,
        .Input2 = INACTIVE,
        .CurrentState = Stop,
        .NextStateFuncPtr = NextStateDiagram,
        .IntervalCounter = 0,
        .CurrentNote = NOTE_SILENT,
        .JoystickDirection = JOYSTICK_CENTER,
        .SongIndex = 0
    };

    InitializeBoosterpack(CLOCK_FREQUENCY);
    InitializeADC(ADC0, &JoystickADCConfig);
    InitializeDAC(DAC0, &SpeakerDACConfig);

    LCD_Init();
    LCD_FillScreen(LCD_BLACK);
    LCD_SetTextColor(LCD_CYAN);

    Group1.CallbackObject = (void *) &Buzzer_Pushbutton_FSM;
    Dac0.CallbackObject = (void *) &Buzzer_Pushbutton_FSM;

    __disable_irq();

    BP_S1_PORT->POLARITY15_0 = BP_S1_POL_RISING;   // Rising-edge interrupt
    BP_S1_PORT->CPU_INT.ICLR = BP_S1_MASK;            // Clear interrupt bit
    BP_S1_PORT->CPU_INT.IMASK = BP_S1_MASK;           // Enable the S1 interrupt.

    BP_S2_PORT->POLARITY15_0 |= BP_S2_POL_RISING;    // Rising-edge interrupt
    BP_S2_PORT->CPU_INT.ICLR |= BP_S2_MASK;            // Clear interrupt bit
    BP_S2_PORT->CPU_INT.IMASK |= BP_S2_MASK;           // Enable the S2 interrupt (using OR so both interrupts are acitve)

    // Enable NVIC interrupt and set interrupt priority.
    __NVIC_EnableIRQ(BP_S1_INTERRUPT);

    __NVIC_EnableIRQ(BP_S2_INTERRUPT);
    __NVIC_SetPriority(BP_S2_INTERRUPT,0);

    __enable_irq();

    // Configure timer G8 to use for the time delay.
    __disable_irq();
    TimerG8.CallbackObject = (void *) &Buzzer_Pushbutton_FSM;
    InitializeTimerClock(TIMG8,&TimerG8ClockConfig);
    InitializeTimerCompare(TIMG8,&TimerG8TimerConfig);
    InitializeTimerInterrupt(TIMG8,&TimerG8InterruptConfig);
    EnableTimer(TIMG8);
    __enable_irq();

    char OutputBuffer[200];

    //Text on the LCD: the song name, the name of each note as it plays,
    //and the player status (playing or stopped), updating as S1 starts
    //and S2 stops the song

    char *CurrStateStr;
    char *JstckDirStr;

    while (1) {
        __WFI(); // wait for interrupt
        if(refresh_flag == TRUE) {
            refresh_flag = FALSE;
            LCD_SetCursor(0, 0);
            CurrStateStr = (Buzzer_Pushbutton_FSM.CurrentState ? "Playing" : "Paused");
            if(Buzzer_Pushbutton_FSM.JoystickDirection == JOYSTICK_LEFT) JstckDirStr = "Left";
            else if (Buzzer_Pushbutton_FSM.JoystickDirection == JOYSTICK_RIGHT) JstckDirStr = "Right";
            else JstckDirStr = "Center";
            snprintf(OutputBuffer, sizeof(OutputBuffer), "%s\nNote: %s\n%s\nJoystick: %s\n",
                SongLibrary[Buzzer_Pushbutton_FSM.SongIndex].name,
                SongLibrary[Buzzer_Pushbutton_FSM.SongIndex].notes[Buzzer_Pushbutton_FSM.CurrentNote].name,
                CurrStateStr,
                JstckDirStr
                );
            LCD_OutString(OutputBuffer);
        }
    }

    return 0;
}

#define STOP               &TransitionDiagram[0]
#define START           &TransitionDiagram[1]

const FSMPtrType TransitionDiagram[2] = {
    //   Current State          Next State: s2 on, s1 on, s1 off
    {Stop, {STOP, START, STOP}},
    {Start, {STOP, START, START}},
};

FSMState NextStateDiagram(void *FSM)
{
    FSMType * FSM_l = (FSMType *) FSM;
    FSMState NextState = FSM_l->CurrentState;

    //index 0 if s2 on, otherwise 1 if s1 on, 2 if s1 off
    uint32_t CallIndex = 0;
    if (FSM_l->Input2 == 0) {
        CallIndex++;
        if(FSM_l->Input1 == 0) CallIndex++;
    }

    NextState = TransitionDiagram[NextState].NextState[CallIndex]->CurrentState;

    return NextState;
}

void PlayNote(uint32_t frequency) {
    //update delta for the DAC FIFO callback
    delta = (int16_t)(((int32_t)frequency << LUT_SHIFT ) / SAMPLE_RATE);
    f = frequency;
}

//note change and joystick read timer callback
void TimerG8CallbackFunction(void *CallbackObject) {
    FSMType *FSM_l = (FSMType *)CallbackObject;

   
    

    /*

    JOYSTICK ADC READ HERE
    read value, convert to direction, set in FSM_l
    increment SongIndex if right, decrement if left (remember to set IntervalCounter and CurrentNote to 0 too)
    set refresh flag if value changes
    if direction isn't center and we were in STOP, go to START
    
    */
    uint16_t joy_read_value;
    static uint8_t joy_threshold_bool = FALSE;

    uint16_t left_thresh = 1023;
    uint16_t right_thresh = 3071;

    joy_read_value = ReadADC(ADC0);    
    if (joy_read_value < left_thresh && joy_threshold_bool == FALSE) {
        FSM_l->SongIndex--; 
        FSM_l->JoystickDirection = JOYSTICK_LEFT;
        FSM_l->CurrentNote = 0; 
        FSM_l->IntervalCounter = 0; 
        refresh_flag = TRUE;
        FSM_l->CurrentState = Start;
        joy_threshold_bool = TRUE;
    }
    
    else if (joy_read_value > right_thresh  && joy_threshold_bool == FALSE) {
        FSM_l->SongIndex++; 
        FSM_l->JoystickDirection = JOYSTICK_RIGHT;
        FSM_l->CurrentNote = 0; 
        FSM_l->IntervalCounter = 0; 
        refresh_flag = TRUE;
        FSM_l->CurrentState = Start;
        joy_threshold_bool = TRUE;
    }
    else if (joy_read_value < 3071 || joy_read_value > 1023) {
        FSM_l->JoystickDirection = JOYSTICK_CENTER;
        refresh_flag = TRUE;
        joy_threshold_bool = FALSE;
    }

    //loop around song library functionality
    if(FSM_l->SongIndex == library_size) FSM_l->SongIndex = 0;
    else if(FSM_l->SongIndex == -1) FSM_l->SongIndex = library_size - 1;

    if (FSM_l->CurrentState == Stop) {
        PlayNote(NOTE_SILENT);
    }
    else if (TIMG8->CPU_INT.IIDX == GPTIMER_CPU_INT_IIDX_STAT_Z && FSM_l->CurrentState == Start) {
        FSM_l->IntervalCounter += 1;
        Note note = SongLibrary[FSM_l->SongIndex].notes[FSM_l->CurrentNote];
        if(FSM_l->IntervalCounter == note.delay) {
            FSM_l->CurrentNote += 1;
            FSM_l->IntervalCounter = 0;
            PlayNote(NOTE_SILENT);
            refresh_flag = TRUE;
        }
        else {
            PlayNote(note.note_frequency);
        }

        //loop around song functionality
        if(FSM_l->CurrentNote == SongLibrary[FSM_l->SongIndex].length) {
            FSM_l->CurrentNote = 0;
            refresh_flag = TRUE;
        }
    }
}

void Group1CallbackFunction(void *CallbackObject) {
    FSMType *FSM_l = (FSMType *)CallbackObject;

    //two reads from the same port, each could be either S1 or S2
    uint32_t read1 = BP_S1_PORT->CPU_INT.IIDX;
    uint32_t read2 = BP_S2_PORT->CPU_INT.IIDX;

    FSM_l->Input1 = FALSE;
    FSM_l->Input2 = FALSE;
    if (read1 == (BP_S1_PIN+1) || read2 == (BP_S1_PIN+1)) {
        FSM_l->Input1 = TRUE;
    }
    if (read1 == (BP_S2_PIN+1) || read2 == (BP_S2_PIN+1)) {
        FSM_l->Input2 = TRUE;
    }

    FSM_l->CurrentState = FSM_l->NextStateFuncPtr(FSM_l);

    //refresh on every press even if state doesn't change (safer)
    refresh_flag = TRUE;
}

//use 0Hz as silence, otherwise use formula
uint32_t ConvertFrequency(uint32_t NoteFrequency) {
    if(NoteFrequency == 0) return 0;
    return (PROJECT_CLOCK_FREQUENCY / ((32) * NoteFrequency));
}

// Called from DAC0_IRQHandler when the FIFO is half empty
static void DACFifoRefill(void *CallbackObject)
{
    // IIDX names the pending interrupt; reading it also clears that flag.
    switch (DAC0->CPU_INT.IIDX) {
        case DAC12_CPU_INT_IIDX_STAT_FIFO1B2IFG:   // FIFO half empty
            if(f != 0) {
                //play at current frequency, 0.01 is volume scaler
                WriteDAC(DAC0, 0.01 * (LUT[phase_accum]) + 2047);
            
                phase_accum += delta;
                phase_accum &= LUT_SIZE-1;
            }
            else {
                WriteDAC(DAC0, DAC_MIDSCALE);
            }
            break;
        default:
            break;
    }
}
