#ifndef _CONFIG_H  
#define _CONFIG_H
//#define _TARGET_CLASS_5xxx
#define _TARGET_IC      5504

#define FW_VERSION      23

#define ENABLE_USB         0//1 
#define ENABLE_MUTE        0
#define ENABLE_SWITCH        1
/* 1: mach MISAM-JS728-RX-V10 - encoder (xoay + nut nhan) noi vao chip BP, SAM khong con nut:
 *    - P0.0 khong con la nut nguon (gio la SAM-EN_MIC2), bo quet nut ADC
 *    - cap nguon bang nut (khong cam USB) -> tu bat may; dang cam sac -> doi BP gui CMD_SET_ON
 *    - tat may: BP gui CMD_SET_OFF (giu nut); BP gui CMD_MOVE / CMD_SELECT_CHANGE khi co thao tac
 * 0: mach cu - nut nguon P0.0 + nut ADC tren SAM */
#define BOARD_ENCODER_ON_BP  1
#define _USE_GLOBAL_PRESET 1
#define ENABLE_SLEEP_BK         0//1

#define UART_BAUDRATE                           115200//(57600) //supported are 31250, 38400 or 57600
#define UART1					(0x00)			
#define UART2					(0x01)	
#define UART_ALL				(0x02)	
//Timer0 reload value for 9,87ms, used for GM2Synth (env & lfo), do not change!
#define TIMER0V		(0x10000-(0.00987*UART_BAUDRATE*16))
/**************************************
Vol : Gain (-116(->-20db)-> 12dB)
EQ Bass,Treble:  Biquad (-24 -> 15 dB)
Echo: EchoInputLevel (0->100%)
Reverb: RevLevel (0->100%)
Delay: EchoTime (20->650 ms)
/***************************************/
/*
Converts linearValue parameter[0..0x7FFF] to 20*log10(linearValue/0x7FFF)+12. 
linearValue is the gain value, 0x7FFF=+12dB .. 0x5A9D=+9dB .. 0x4026=+6dB  0x2D6A=+3db .. 0x2000=0dB .. 0x16C3=-3dB ..0x1332=-4dB .. 0x1000=-6dB, .. 0=-Inf 
vd: 20*log10(linearValue/0x7FFF)+12=-3
 ->log10(linearValue/0x7FFF)=(-3-12)/20
 ->linearValue/0x7FFF=10^((-3-12)/20)
 ->linearValue=0x7FFF*10^((-3-12)/20)
log⁡(a)=b có nghĩa là 10^b=a
0x7FFF=32767 
-> % = (linearValue / 0x7FFF) × 100
->linearValue=%/100*0x7FFF
-> db=20*log(linearValue:0x7FFF)+12
-> linearValue=0x7FFF*10^((db-12)/20)

12=100%=0x7FFF    
9=70%=0x5A9D
8=60%=0x4ccc    
6=50%=0x4000
3=35%=0x2D6A
0=25%=0x2000
-3=18%=0x16C3
-4=15%=0x1332
-6=12%=0x1000
*/
#define UI_VALUE_MIN		0
#define UI_VALUE_MAX		16//254//100
#define UI_VALUE_MID		(UI_VALUE_MAX - UI_VALUE_MIN)/2

#define UI_VALUE_EFFECT_MAX		3

//các giá trị *10 để lấy giá trị x.x, vì kiểu float không dùng được
#define GAIN_MIN        -1160 // dB
#define GAIN_MIN_START    -200 // dB
#define GAIN_OUT_VOLUME_MIN_START    -400 // dB


#if ENABLE_SWITCH
#define UI_MASTER_VOLUME_MIN_MIC       GAIN_MIN_START
#define UI_MASTER_VOLUME_MID_MIC      0 
#define UI_MASTER_VOLUME_MAX_MIC      120  
#else
#define UI_MASTER_VOLUME_MIN_MIC    GAIN_OUT_VOLUME_MIN_START //GAIN_MIN
#define UI_MASTER_VOLUME_MID_MIC      -120  
#define UI_MASTER_VOLUME_MAX_MIC      0  
#endif
#define UI_MASTER_VOLUME_MIN_LINE       GAIN_MIN_START
#define UI_MASTER_VOLUME_MID_LINE      0 
#define UI_MASTER_VOLUME_MAX_LINE      120

#define UI_MIC_VOLUME_MIN     GAIN_MIN_START
#define UI_MIC_VOLUME_MID      0  
#define UI_MIC_VOLUME_MAX      120  

//giá trị Freq từ 20->20k, truyền giá trị valueF<<12 xuống SAM. vd: 20=0x14-> SAM=00014000, 10k=0x2710 -> truyền SAM= 002710000
#define UI_MIC_HPF_MIN         20
#define UI_MIC_HPF_MAX         20000
#define UI_MIC_HPF_DEFAULT     60
/*
//in range 0..0x7FFE = 0...100%
->linearValue=value/100*0x7FFF
*///EchoInputLevel
#define UI_MIC_ECHO_MIN         0   // %
#define UI_MIC_ECHO_MID         450
#define UI_MIC_ECHO_MAX         900//1000
//RevLevel
#define UI_MIC_REVERB_MIN       0   
#define UI_MIC_REVERB_MID       500
#define UI_MIC_REVERB_MAX       1000
//RevHDamp
#define UI_MIC_RevHDamp_MIN       0   
#define UI_MIC_RevHDamp_MID       153
#define UI_MIC_RevHDamp_MAX       500
//EchoFeedback
#define UI_MIC_REPEAT_MIN       0  
#define UI_MIC_REPEAT_MIN_START 400 
#define UI_MIC_REPEAT_MID       700
#define UI_MIC_REPEAT_MAX       1000
// //EchoLDamp
// #define UI_MIC_EchoLDamp_MIN       0   
// #define UI_MIC_EchoLDamp_MID       500
// #define UI_MIC_EchoLDamp_MAX       1000
// //EchoHDamp
// #define UI_MIC_EchoHDamp_MIN       0   
// #define UI_MIC_EchoHDamp_MID       500
// #define UI_MIC_EchoHDamp_MAX       1000
/*
//in range 0..0x7FFE = 20ms...650ms
-> linearValue=(value-20)*0x7FFE/(650-20);
*///EchoTime
#define UI_MIC_DELAY_MIN        200
#define UI_MIC_DELAY_MIN_START  1000
#define UI_MIC_DELAY_MID        1900//2210//4420 
#define UI_MIC_DELAY_MAX        2500//6500//2500//6500

// #define UI_MIC_BASS_MIN       -120 
// #define UI_MIC_BASS_MID       0 
// #define UI_MIC_BASS_MAX       120  

// #define UI_MIC_TREB_MIN       -120 
// #define UI_MIC_TREB_MID       0 
// #define UI_MIC_TREB_MAX       120 

//range EQ_gain: [ 01000h .. 04000h .. 05E00h ] -> [ -24dB .. 0dB .. +15dB ], step 0.5=0x100, 1=0x200
//cách tính: max=15dB=0x5Exx, giảm 1 là 15-1=0x5Exx - (1x2)=0x5Cxx //lấy giá trị x2
#define EQ_GAIN_MIN   -120
#define EQ_GAIN_MID   0
#define EQ_GAIN_MAX   120

#define EQ_GAIN_MID_SAM   0x40//0dB

#define GAIN_0_SAM   0x2000
//#define GAIN_Minus_6_SAM   0x1000

enum {
    cmd_OK,
    cmd_FAIL,
};

enum {
    DSP1_LIVEMIC,
    DSP2_LIVEMIC,
    DSP3_FBC,    
    //DSP4_MIXPAXT,
    DSP4_LIVEMIC
};
// ko cắm:
// charge_det=1, plugin_det=0
// cắm vào
// charge_det=0, plugin_det=1
// đầy
// charge_det=1, plugin_det=1
enum {
    CHARGE_UN_PLUS,
    CHARGE_PLUS,  
    CHARGE_DONE,    
};

enum {
    MOVE_UP,    
    MOVE_DOWN, 
    MOVE_UP_HOLD,    
    MOVE_DOWN_HOLD,    
};
// bypass: 0=normal work, 1=bypass all notch filters
enum {
    FBC_ON,    
    FBC_OFF,    
};
enum {        
    TURN_OFF, 
    TURN_ON,
    TURN_NONE,   
};
enum {
   OUTPUT_MIC,
   OUTPUT_LINEIN, 
};
// enum {        
//     EFFECT_OFF,
//     EFFECT_MonoEcho_Reverb=12,  
// };
// enum {        
//     AUTO_OFF, 
//     AUTO_ON,
//     // AUTO_10,   
//     // AUTO_15,
//     // AUTO_30,
//     // AUTO_60,
// };
// enum {    
//     CMD_MIC_VOL,
//     CMD_ECHO,
//     CMD_DELAY,    
//     CMD_REVERB, 
//     CMD_MIC_BASS,    
//     CMD_MIC_TREB, 
//     //CMD_MIC_MID,   
//     CMD_FILTER_L, 
//     CMD_FILTER_H,
//     //CMD_EFFECT,   
//     CMD_MIC_FBC,
//     CMD_MIC_DEFAULT,  
    
//     CMD_POWER=20,   
//     CMD_PANEL_SYNC,
//     CMD_CHARGE_DET,
//     CMD_BATTERY_VALUE,
//     CMD_DEVICES_CONNECT,
//     CMD_SAVE,	
//     CMD_RESET_FACTORY,
    

//     CMD_MOVE,
//     CMD_SET_CHANGE,	
//     CMD_SELECT_CHANGE,
// };

enum {
    CMD_MIC_1_VOL,   
    //CMD_MIC_1_EFFECT, 
    CMD_MIC_1_ECHO,     
    CMD_MIC_1_DELAY,
    //CMD_MIC_1_REVERB, 
    CMD_MIC_1_REPEAT,         
    CMD_MIC_1_BASS, 
    CMD_MIC_1_MID,
    CMD_MIC_1_TREBLE,

    CMD_MIC_2_VOL,  
    //CMD_MIC_2_EFFECT, 
    CMD_MIC_2_ECHO, 
    CMD_MIC_2_DELAY,
    //CMD_MIC_2_REVERB,
    CMD_MIC_2_REPEAT,  
    CMD_MIC_2_BASS, 
    CMD_MIC_2_MID,
    CMD_MIC_2_TREBLE,    

    CMD_MUSIC_VOL, 
    CMD_MUSIC_BASS, 
    CMD_MUSIC_MID,
    CMD_MUSIC_TREBLE,

    CMD_MIC_REVERB_VOL,
    CMD_MIC_REVERB_TIME,
    CMD_MIC_REVERB_HDAMP,
    CMD_MIC_ECHO_LDAMP,
    CMD_MIC_ECHO_HDAMP,

    CMD_MASTER_VOL,  
    CMD_MIC_MASTER,  
    CMD_MIC_EFFECT,
    CMD_MIC_FBC,
    CMD_MUSIC_BASSBOOST,
    CMD_MUSIC_ENHANCER,
    CMD_CONTROL_LINK,
    CMD_AUTO_POWEROFF,
    CMD_OUTPUT,

    CMD_MIC_1_HPF,
    CMD_MIC_2_HPF, 
    
    CMD_MIKE_T_0,
    CMD_MIKE_T_1,
    CMD_MIKE_T_2,
    CMD_MIKE_T_3,
    CMD_MIKE_T_4,
    // CMD_MIKE_T_5,
    // CMD_MIKE_T_6,

    CMD_MIKE_G_0,
    CMD_MIKE_G_1,
    CMD_MIKE_G_2,
    CMD_MIKE_G_3,
    CMD_MIKE_G_4,
    // CMD_MIKE_G_5,
    // CMD_MIKE_G_6,

    CMD_MIKE_F_0,
    CMD_MIKE_F_1,
    CMD_MIKE_F_2,
    CMD_MIKE_F_3,
    CMD_MIKE_F_4,
    // CMD_MIKE_F_5,
    // CMD_MIKE_F_6,

    CMD_MIKE_Q_0,
    CMD_MIKE_Q_1,
    CMD_MIKE_Q_2,
    CMD_MIKE_Q_3,
    CMD_MIKE_Q_4,
    // CMD_MIKE_Q_5,
    // CMD_MIKE_Q_6,

    CMD_BLUETOOTH, 
    CMD_AUDIO_MODE,

    CMD_MIC_ECHO_OutputLevel_L=100,
    CMD_MIC_ECHO_OutputLevel_R,
    CMD_MIC_ECHO_OutputPhase_L,
    CMD_MIC_ECHO_OutputPhase_R,
    CMD_MIC_REVERB_InputLevel,
    CMD_MIC_REVERB_PreHP,
    CMD_MIC_REVERB_ToneGain,
    CMD_MIC_REVERB_ToneFreq,
    
    CMD_SAVE=150,
    CMD_RESET,
    CMD_MOVE,
    CMD_SELECT_CHANGE,
    CMD_ROTARY,

    CMD_POWER=200,   
    CMD_PANEL_SYNC,
    CMD_CHARGE_DET,
    CMD_BATTERY_VALUE,
    CMD_DEVICES_CONNECT,
    CMD_MIC_PAIR,
    CMD_BT_DISCONNET,
    CMD_INFO,
    CMD_SET_OFF,
    CMD_SET_ON,     // BP -> SAM: bat may (mach encoder: nut nguon noi vao BP)

    CMD_TOTAL,
};
//===============================================================================
#define MAX16B                      (0xFFFF)
typedef struct _tagFILTER_PEQ {                                  
    WORD    f0;     // Filter Corner frequency (0 < f0 < fs*5/12)
    WORD    Q;      // Filter Q in range 0.03..100               
    WORD    dBGain; // Passband Gain (0=unity)                   
    WORD    biqType;                                             
} _FILTER_PEQ;      

typedef enum
{
	BIQ_PEAK,
	BIQ_LOWSHELF,
    BIQ_HIGHSHELF,
	BIQ_LOWPASS,
    BIQ_HIGHPASS,
    BIQ_BANDPASS,
	BIQ_NOTCH,
} BIQUAQ_TYPE;
typedef enum
{
	DSP_MIXPA,
	DSP_LIVEMIC,
	DSP_FBC,
	DSP_SPDIF
} DSP_TYPE;

typedef enum {
	PEQ_BANDS_MAX_MIKE = 5,//7,
}PEQ_BANDS;
typedef enum {
	PEQ_BLOCK_MIKE,
	PEQ_BLOCK_MAX
} PEQ_BLOCK;
// typedef enum
// {
// 	BIQUAD_CMD_SIZE = 0x40,

// 	BIQUAD_CMD_MIKE1_T = 0x3003,
// 	BIQUAD_CMD_MIKE1_G = 0x3003 + BIQUAD_CMD_SIZE,
// 	BIQUAD_CMD_MIKE1_F = 0x3103,
// 	BIQUAD_CMD_MIKE1_Q = 0x3103 + BIQUAD_CMD_SIZE,
// }NRPN_SLIDER;
//Set result of Set EQ
typedef enum 
{
	CMD_NOT_EXISTED,
	CMD_ERROR_CODE,
	CMD_BYPASSED,
	CMD_DONE
} CMD_RESULT;

typedef struct MyData{
  //WORD init;
  WORD Mic_1_Vol; 
  //WORD Mic_1_Effect; 
  WORD Mic_1_Echo;
  WORD Mic_1_Delay;
  //WORD Mic_1_Reverb;
  WORD Mic_1_Repeat;
  WORD Mic_1_Bass;  
  WORD Mic_1_Mid;  
  WORD Mic_1_Treb;
  WORD Mic_1_HPF;
  
  WORD Mic_2_Vol; 
  //WORD Mic_2_Effect; 
  WORD Mic_2_Echo;
  WORD Mic_2_Delay;
  //WORD Mic_2_Reverb;
  WORD Mic_2_Repeat;
  WORD Mic_2_Bass;  
  WORD Mic_2_Mid;  
  WORD Mic_2_Treb;
  WORD Mic_2_HPF;

  WORD Mic_Reverb_Vol;
  WORD Mic_Reverb_Time;
  WORD Mic_Reverb_Damping;
  WORD Mic_ECho_LDamping;
  WORD Mic_ECho_HDamping;

  WORD Master_vol;  
  WORD Mic_Effect;
  WORD Mic_FBC; 
  WORD Mic_Control_link;
  WORD Auto_PowerOff;
  //WORD Output;

  WORD Music_Vol; 
  WORD Music_Bass;  
  WORD Music_Mid;  
  WORD Music_Treb;
  WORD Music_Bassboost; 
  WORD Music_Enhancer; 

  WORD Mic_Master; 
  _FILTER_PEQ filterParamsMike[PEQ_BANDS_MAX_MIKE];
}MyData_t;
typedef struct format_data
{
    WORD cmd;
    WORD value;   
}format_data_t;

enum {
    ADC_BATERY,
    ADC_BTN,    
};
enum {
    MIC_WAIT,
    MIC_SLEEP, 
    MIC_WAKEUP  , 
};

#endif
