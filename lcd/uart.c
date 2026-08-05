#include <system.h>
#include <sys5000.h>
#include <libFX5000.h>
#include <trace.h>
#include <string.h>
#include <libmidi.h>
#include "uart.h"
#include "../dsp/midictrl.h"
#include "../dsp/dspDesigner.h"
#include "../lib.h"
#include "../biquad.h"
#include "../config.h"
#include "../bk9532/bk9532.h"
#include "../sys/sys_io.h"

//20,30,50,70,100,120,140,170,200,210,220,225,230,235,240,245,250
//WORD arr_delay[17] = {0x0,0x0590,0x10B1,0x1BD3,0x2C85,0x37A6,0x42C7,0x5379,0x642B,0x69BC,0x6F4D,0x7215,0x74DD,0x77A6,0x7A6E,0x7D36,0x7FFF};


extern MyData_t  myData;
extern WORD	output_mode;
extern WORD	iNeedSaveFlash;
extern void main_sendCmdPower();
extern void setPowerOff();
extern WORD getValueBatery();
void delayMsec(WORD ms);
void uart_init(void)
{
	// _MIDI_Init: send ,receive được trên 31250,38400 or 57600, nếu chạy 115200 thì chỉ truyền tốc độ tối đa (57600)
	// _MIDI_InitEx: send ,receive được trên 115200
	//đọc thanh ghi CONTROLPORT thì value=0x2B36 ->MIDI1EN=1 (Bit 13 – MIDI1EN: Enable MIDI1 IN to be stored into FIFO)
	//_MIDI_Init(UART_BAUDRATE);	
	_MIDI_InitEx(UART_BAUDRATE);// Same as MIDI_Init without Baudrate limitation
	_MIDI_InitEvent(); 
}

WORD bProgramInDebugMode = 0;

#define PACK_START_CODE1         0xA5
#define PACK_START_CODE2         0x5A
#define PACK_STOP_CODE          0x16
//#define PACK_USER_CODE          0xFC
#define PACK_USER_CODE 			0xFA
#define PACK_DATA_LEN           3

WORD McFifo[0x400];		// FIFO for Micro-channel (must be power of two!)
_SYS_CCBWRAPPER Uart1Callback;

//data sending to MIDI-OUT1:
struct {
	_SYS_STREAMHEAD h;
	WORD StreamData[0x400];         // FIFO for MIDI2 out
} MIDI1OutStream;
_SYS_CCBWRAPPER MIDI1StreamFlushCallback;

format_data_t uart1_data;
WORD iDataCnt=0;

// send data to MIDI_OUT1
//SendToMidiOut1
void uart1_send_byte(WORD data)
{
	data &= 0xff;
	_Sys_StreamWriteByte(&MIDI1OutStream.h, data);     // add data to output FIFO
	do {
		//wait, try to send immediately
	} while(!_Sys_UartFlushStream(&MIDI1OutStream.h));
}
void uart1_send_cmd(WORD cmd, WORD value)
{
	//TRACE("uart1_send_cmd=%x", cmd);
	//TRACE("value=%x", value);
	uart1_send_byte(PACK_START_CODE1 & 0xFF);
	uart1_send_byte(PACK_START_CODE2 & 0xFF);
	uart1_send_byte(PACK_USER_CODE & 0xFF);
	uart1_send_byte(PACK_DATA_LEN & 0xFF); 
	//uart1_send_byte((cmd >> 8) & 0xFF);
	uart1_send_byte((cmd) & 0xFF);
	uart1_send_byte((value >> 8) & 0xFF);
	uart1_send_byte((value) & 0xFF);
	uart1_send_byte(PACK_STOP_CODE & 0xFF);	

	// uart1_send_byte((cmd >> 8) & 0xFF);
	// uart1_send_byte((cmd) & 0xFF);
	// uart1_send_byte((value >> 8) & 0xFF);
	// uart1_send_byte((value) & 0xFF);
}

WORD HandleUart1Data(_SYS_CCB_USER_P dummy, WORD data)
{
	//A5 5A FC 03 14 00 00 16: power off
	//TRACE("data received on UART1", data);
	//TRACE("iDataCnt=%d", iDataCnt);
	data &= 0xFF;	// mask away ID bits
	switch(iDataCnt) 
	{
		case 0:
			if (iDataCnt == 0 && data == PACK_START_CODE1) 
				iDataCnt++;
			break;
		case 1:
			if (iDataCnt == 1 && data == PACK_START_CODE2) 
				iDataCnt++;			
			else 
				iDataCnt = 0;			
			break;
		case 2:
			if (iDataCnt == 2 && data == PACK_USER_CODE)
				iDataCnt++;
			else
				iDataCnt = 0;			
			break;	
		case 3: //len
			if (iDataCnt == 3)
				iDataCnt++;
			else
				iDataCnt = 0;
		break;
		case 4://cmd
			if (iDataCnt==4) {
				uart1_data.cmd = data;
				iDataCnt++;
			}else
				iDataCnt = 0;
			break;		
		case 5: //value1
			if (iDataCnt==5) {
				uart1_data.value = data<< 8;
				iDataCnt++;
			}else
				iDataCnt = 0;
			break;
		case 6://value2
			if (iDataCnt==6) {
				uart1_data.value |= data;
				iDataCnt++;
			}else
				iDataCnt = 0;
			break;
		case 7:	
			if (iDataCnt==7 && data == PACK_STOP_CODE){
				uart_cmd_parse(uart1_data.cmd, uart1_data.value,FALSE);
			}
				iDataCnt = 0;
			break;
	}
	return 1;
}

void uartMC_init(void)
{
	//Use MC for uart2 RD/WR
	//Use MC for uart1 WR, uart1 RD use from Midi class handle, because value will be exactly
	//Must be init after Check ICBM


	bProgramInDebugMode = _Sys_DebuggerConnected();
	if (bProgramInDebugMode) {
		TRACE("Debug. No UART2", bProgramInDebugMode);
	}
	

	// initialize Micro-channel handler (serial MIDI & MPU)...
	_Sys_McSetFifo(McFifo, sizeof(McFifo));		//set FIFO for Micro-channel

	// initialize MIDI_IN...
	_Sys_CcbwInit(&Uart1Callback, HandleUart1Data, 0);
	_Sys_McSetCallbackHandler(_SYS_MCCHN_UART, &Uart1Callback); // data received on MIDI_IN
	_Sys_UartEnable(1);		// enable serial MIDI_IN port through Micro-channel FIFO

#if 1
	// initialize MIDI1 out FIFO...
	 _Sys_CcbwInit(&MIDI1StreamFlushCallback,(_SYS_CCALLBACKFUNC)_Sys_UartFlushStream, 0);
	 _Sys_StreamInit(&MIDI1OutStream.h, sizeof(MIDI1OutStream), &MIDI1StreamFlushCallback);
#endif
}

void uartMC_check_fifo(void)
{
	_Sys_McPoll(10);
}

void uart_send_cmd(WORD cmd, WORD value)
{
	//TRACE("uart_send_cmd uartnum=%d",uartnum);
	//TRACE("uart_send_cmd cmd=%d",cmd);
	//TRACE("uart_send_cmd value=%d",value);
	uart1_send_cmd(cmd,value);	
}


void uart_cmd_parse(WORD cmd, WORD value,WORD iInit)
{	
	//WORD tmp;
	DWORD valueConvert;
	
	//TRACE("uart_cmd_parse cmd=%x",cmd);	
	//TRACE("value=%x",value);		
		switch (cmd)
		{		
			case CMD_POWER:				
				main_sendCmdPower();	
				break;
			case CMD_SET_OFF:
				TRACE("CMD_SET_OFF =%x",value);	
				setPowerOff();	
				break;
			case CMD_BATTERY_VALUE:
				uart_send_cmd(CMD_BATTERY_VALUE, getValueBatery());
				break;			
			case CMD_PANEL_SYNC:				
				TRACE("CMD_PANEL_SYNC %x",value);
				syncDataToPanel();		
				break;				
			case CMD_MIC_1_VOL:	
				//TRACE("CMD_MIC1_VOL %d",value);
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_2_VOL,value,iInit,TRUE,valueConvert);
				
				break;
			case CMD_MIC_2_VOL:
				//TRACE("CMD_MIC2_VOL %d",value);
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_1_VOL,value,iInit,TRUE,valueConvert);				
				break;				
			case CMD_MIC_1_ECHO:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_2_ECHO,value,iInit,TRUE,valueConvert);				
				break;	
			case CMD_MIC_2_ECHO:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_1_ECHO,value,iInit,TRUE,valueConvert);				
				break;							
			case CMD_MIC_1_DELAY:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_2_DELAY,value,iInit,TRUE,valueConvert);				
				break;	
			case CMD_MIC_2_DELAY:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_1_DELAY,value,iInit,TRUE,valueConvert);				
				break;						 
			
			case CMD_MIC_1_REPEAT: 
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_2_REPEAT,value,iInit,TRUE,valueConvert);				
				break;
			case CMD_MIC_2_REPEAT: 
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_1_REPEAT,value,iInit,TRUE,valueConvert);				
				break;	
			case CMD_MIC_1_BASS:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_2_BASS,value,iInit,TRUE,valueConvert);				
				break;	
			case CMD_MIC_2_BASS:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_1_BASS,value,iInit,TRUE,valueConvert);				
				break;
			case CMD_MIC_1_MID:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_2_MID,value,iInit,TRUE,valueConvert);				
				break;	
			case CMD_MIC_2_MID:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_1_MID,value,iInit,TRUE,valueConvert);				
				break;						
			case CMD_MIC_1_TREBLE:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_2_TREBLE,value,iInit,TRUE,valueConvert);				
				break;  
			case CMD_MIC_2_TREBLE:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_1_TREBLE,value,iInit,TRUE,valueConvert);				
				break; 
			case CMD_MIC_1_HPF:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_2_HPF,value,iInit,TRUE,valueConvert);				
				break;  
			case CMD_MIC_2_HPF:
				valueConvert=cmd_execute(cmd,value,iInit,FALSE,0);
				if(myData.Mic_Control_link)
					cmd_execute(CMD_MIC_1_HPF,value,iInit,TRUE,valueConvert);
				break; 		
			case CMD_MASTER_VOL: 
				value=checkRangeValue(cmd,value);				
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Master_vol=value;
				}
				valueConvert=ConvertValueToSAM((DWORD)value,cmd);
				TRACE("CMD_MASTER_VOL =%x",valueConvert);
				_LiveMic_Gain_LinearGainValue(dsp[DSP4_LIVEMIC], dsp4pcs[11],valueConvert);
				break;	
			case CMD_MIC_MASTER: 
				value=checkRangeValue(cmd,value);				
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Mic_Master=value;
				}
				valueConvert=ConvertValueToSAM((DWORD)value,cmd);
				_FBCancel_Gain_LinearGainValue(dsp[DSP3_FBC], dsp3pcs[2], valueConvert);				
				break;		
			case CMD_MIC_REVERB_VOL: 				
			case CMD_MIC_REVERB_TIME: 				 	
			case CMD_MIC_REVERB_DAMPING: 
			case CMD_MIC_ECHO_LDAMP: 
			case CMD_MIC_ECHO_HDAMP: 
				cmd_execute(cmd,value,iInit,FALSE,0);				
				break; 			
			case CMD_MIC_EFFECT: 
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Mic_Effect=value;
				}

				if(myData.Mic_Effect==TURN_OFF)
				{
					_LiveMic_MixN_LinearGainValue(dsp[DSP2_LIVEMIC], dsp2pcs[8],0, 0);
					_LiveMic_MixN_LinearGainValue(dsp[DSP2_LIVEMIC], dsp2pcs[8],1, 0);
					
					_LiveMic_MixN_LinearGainValue(dsp[DSP1_LIVEMIC], dsp1pcs[8],0, 0);
					_LiveMic_MixN_LinearGainValue(dsp[DSP1_LIVEMIC], dsp1pcs[8],1, 0);

					_LiveMic_MixN_LinearGainValue(dsp[DSP4_LIVEMIC], dsp4pcs[5],0, 0);
					_LiveMic_MixN_LinearGainValue(dsp[DSP4_LIVEMIC], dsp4pcs[5],1, 0);
				}else
				{					
					_LiveMic_MixN_LinearGainValue(dsp[DSP2_LIVEMIC], dsp2pcs[8],0, GAIN_0_SAM);
					_LiveMic_MixN_LinearGainValue(dsp[DSP2_LIVEMIC], dsp2pcs[8],1, GAIN_0_SAM);
					
					_LiveMic_MixN_LinearGainValue(dsp[DSP1_LIVEMIC], dsp1pcs[8],0, GAIN_0_SAM);
					_LiveMic_MixN_LinearGainValue(dsp[DSP1_LIVEMIC], dsp1pcs[8],1, GAIN_0_SAM);

					_LiveMic_MixN_LinearGainValue(dsp[DSP4_LIVEMIC], dsp4pcs[5],0, GAIN_0_SAM);
					_LiveMic_MixN_LinearGainValue(dsp[DSP4_LIVEMIC], dsp4pcs[5],1, GAIN_0_SAM);
				}
				break;	
			case CMD_MUSIC_VOL:
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Music_Vol=value;
				}				
			 	break;	
			case CMD_MUSIC_BASS:
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Music_Bass=value;
				}				
			 	break;		
			case CMD_MUSIC_MID:
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Music_Mid=value;
				}				
			 	break;		
			case CMD_MUSIC_TREBLE:
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Music_Treb=value;
				}				
			 	break;		
			case CMD_MUSIC_BASSBOOST:
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Music_Bassboost=value;
				}				
			 	break;		
			case CMD_MUSIC_ENHANCER:
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Music_Enhancer=value;
				}				
			 	break;												
			case CMD_MIC_FBC:
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Mic_FBC=value;
				}
				TRACE("CMD_MIC_FBC %x",value);
				//_FBCancel_Bypass( dsp[DSP3_FBC], value );	// bypass: 0=normal work, 1=bypass all notch filters
				//_FBCancel_Bypass( dsp[DSP3_FBC], value==TURN_OFF?FBC_OFF:FBC_ON );	// bypass: 0=normal work, 1=bypass all notch filters
				//_FBCancel_SetMode( dsp[DSP3_FBC], value==0?FBC_OFF:FBC_ON);
				if(value==TURN_ON)
				{
					_FBCancel_Bypass( dsp[DSP3_FBC], FBC_ON);	// bypass: 0=normal work, 1=bypass all notch filters
					_FBCancel_SetMode( dsp[DSP3_FBC], 1);// Mode: 0=fast detect, 1=default mode, 2=slowest detect
					_MixPA_FreqShifter_OnOff(dsp[DSP1_LIVEMIC], dsp1pcs[2], TURN_ON); // value (0=OFF else ON)
					_MixPA_FreqShifter_OnOff(dsp[DSP2_LIVEMIC], dsp2pcs[2], TURN_ON); // value (0=OFF else ON)
				}else
				{
					_FBCancel_Bypass( dsp[DSP3_FBC], FBC_OFF);	// bypass: 0=normal work, 1=bypass all notch filters
					_MixPA_FreqShifter_OnOff(dsp[DSP1_LIVEMIC], dsp1pcs[2], TURN_OFF); // value (0=OFF else ON)
					_MixPA_FreqShifter_OnOff(dsp[DSP2_LIVEMIC], dsp2pcs[2], TURN_OFF); // value (0=OFF else ON)
				}
			 	break;
			case CMD_CONTROL_LINK:
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Mic_Control_link=value;					
				}
				break;	
			case CMD_AUTO_POWEROFF:
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					myData.Auto_PowerOff=value;
				}
				break;
			case CMD_OUTPUT:
				TRACE("CMD_OUTPUT value= %d",value);
				#if ENABLE_SWITCH
				set_Switch_value(value,iInit);
				#endif
				if(!iInit)
				{
					iNeedSaveFlash=TRUE;
					output_mode=value;
					flash_save_Output(value);
				}		

				setGainOutput();		
			 	break;	
			case CMD_SAVE:
				SaveFlash();
				break;	
			case CMD_RESET:
				resetFactory();
				break;
			default:
			{//lai
				WORD result=biquad_cmd_EQ(cmd,value);
				TRACE("biquad_cmd_EQ result= %d",result);
			}
				break;
		}	
}

DWORD cmd_execute(WORD cmd, WORD value,WORD iInit,WORD iLink,DWORD valueSam)
{	
	DWORD tmp;	
	// TRACE("cmd_execute cmd=%d",cmd);	
	// TRACE("value=%d",value);	
	// TRACE("iLink=%d",iLink);	
	// TRACE("valueSam=%x",valueSam);			
	switch (cmd)
	{
		case CMD_MIC_2_VOL:	
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;		
				myData.Mic_2_Vol=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
				//TRACE("CMD_MIC_2_VOL tmp=%x",tmp);	
			_LiveMic_Gain_LinearGainValue(dsp[DSP1_LIVEMIC], dsp1pcs[1], tmp);
			break;
		case CMD_MIC_1_VOL:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_1_Vol=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
				//TRACE("CMD_MIC_1_VOL tmp=%x",tmp);	
			_LiveMic_Gain_LinearGainValue(dsp[DSP2_LIVEMIC], dsp2pcs[1], tmp);			
			break;	
		
		case CMD_MIC_2_ECHO:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_2_Echo=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			_LiveMic_Effect_EchoInputLevel(dsp[DSP1_LIVEMIC], tmp);
			break;	
		case CMD_MIC_1_ECHO:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_1_Echo=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			_LiveMic_Effect_EchoInputLevel(dsp[DSP2_LIVEMIC], tmp);
			break;							
		case CMD_MIC_2_DELAY:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_2_Delay=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
				//TRACE("CMD_MIC_2_DELAY tmp=%x",tmp);	
			_LiveMic_Effect_EchoTime(dsp[DSP1_LIVEMIC], tmp);
				//TRACE("CMD_MIC_2_DELAY value=%d",value);
			 //TRACE("delay=%x",arr_delay[value]);	
			// _LiveMic_Effect_EchoTime(dsp[DSP1_LIVEMIC], arr_delay[value]);
			break;		
		case CMD_MIC_1_DELAY:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_1_Delay=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
				//TRACE("CMD_MIC_1_DELAY tmp=%x",tmp);	
			_LiveMic_Effect_EchoTime(dsp[DSP2_LIVEMIC], tmp);
			// TRACE("CMD_MIC_1_DELAY value=%d",value);
			//  	TRACE("delay=%x",arr_delay[value]);	
			//  _LiveMic_Effect_EchoTime(dsp[DSP2_LIVEMIC], arr_delay[value]);
			break;						 
		
		case CMD_MIC_2_REPEAT: 
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_2_Repeat=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			_LiveMic_Effect_EchoFeedback(dsp[DSP1_LIVEMIC], tmp);
			break;
		case CMD_MIC_1_REPEAT: 
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_1_Repeat=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			_LiveMic_Effect_EchoFeedback(dsp[DSP2_LIVEMIC], tmp);
			break;	
		case CMD_MIC_2_BASS:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_2_Bass=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			func_SendValueToSAM(DSP1_LIVEMIC,0x0360,tmp,FORMAT_14BIT_PRECISION);
			break;	
		case CMD_MIC_1_BASS:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_1_Bass=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			func_SendValueToSAM(DSP2_LIVEMIC,0x0360,tmp,FORMAT_14BIT_PRECISION);
			break;	
		case CMD_MIC_2_MID:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_2_Mid=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			func_SendValueToSAM(DSP1_LIVEMIC,0x0361,tmp,FORMAT_14BIT_PRECISION);
			break;	
		case CMD_MIC_1_MID:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_1_Mid=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			func_SendValueToSAM(DSP2_LIVEMIC,0x0361,tmp,FORMAT_14BIT_PRECISION);
			break;						
		case CMD_MIC_2_TREBLE:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE; 
				myData.Mic_2_Treb=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			func_SendValueToSAM(DSP1_LIVEMIC,0x0362,tmp,FORMAT_14BIT_PRECISION);
			break;  
		case CMD_MIC_1_TREBLE:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE; 
				myData.Mic_1_Treb=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			func_SendValueToSAM(DSP2_LIVEMIC,0x0362,tmp,FORMAT_14BIT_PRECISION);
			break; 

		case CMD_MIC_2_HPF:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE; 
				myData.Mic_2_HPF=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			func_SendValueToSAM(DSP1_LIVEMIC,0x0344,tmp,FORMAT_28BIT_PRECISION);
			break;  
		case CMD_MIC_1_HPF:
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE; 
				myData.Mic_1_HPF=value;
			}
			if(iLink)
				tmp=valueSam;
			else
				tmp=ConvertValueToSAM((DWORD)value,cmd);
			func_SendValueToSAM(DSP2_LIVEMIC,0x0344,tmp,FORMAT_28BIT_PRECISION);
			break; 	
		case CMD_MIC_REVERB_VOL: 
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_Reverb_Vol=value;
			}
			tmp=ConvertValueToSAM((DWORD)value,cmd);
			_LiveMic_Effect_RevLevel(dsp[DSP4_LIVEMIC], tmp);
			break;
		case CMD_MIC_REVERB_TIME: 
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_Reverb_Time=value;
			}
			tmp=ConvertValueToSAM((DWORD)value,cmd);
			_LiveMic_Effect_RevTime(dsp[DSP4_LIVEMIC], tmp);
			break;	
		case CMD_MIC_REVERB_DAMPING: 
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_Reverb_Damping=value;
			}
			tmp=ConvertValueToSAM((DWORD)value,cmd);
			_LiveMic_Effect_RevHDamp(dsp[DSP4_LIVEMIC], tmp);
			break;	
		case CMD_MIC_ECHO_LDAMP: 
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_ECho_LDamping=value;
			}
			tmp=ConvertValueToSAM((DWORD)value,cmd);
			_LiveMic_Effect_EchoLDamp(dsp[DSP1_LIVEMIC], tmp);
			_LiveMic_Effect_EchoLDamp(dsp[DSP2_LIVEMIC], tmp);
			break;	
		case CMD_MIC_ECHO_HDAMP: 
			value=checkRangeValue(cmd,value);
			if(!iInit)
			{
				iNeedSaveFlash=TRUE;
				myData.Mic_ECho_HDamping=value;
			}
			tmp=ConvertValueToSAM((DWORD)value,cmd);
			_LiveMic_Effect_EchoHDamp(dsp[DSP1_LIVEMIC], tmp);
			_LiveMic_Effect_EchoHDamp(dsp[DSP2_LIVEMIC], tmp);
			break;		
		default:
			break;
	}	
	return tmp;
}

void TurnFBC(WORD value,WORD iInit)
{	
	//TRACE("TurnFBC %x",value);
	uart_cmd_parse(CMD_MIC_FBC,value,iInit);	
}

void syncDataToPanel(void)
{	
	int i;
	main_sendCmdInfo();	
	check_mics_connect(TRUE);	
	uart_send_cmd(CMD_CONTROL_LINK, myData.Mic_Control_link);
	uart_send_cmd(CMD_MIC_1_VOL, myData.Mic_1_Vol);
	uart_send_cmd(CMD_MIC_1_ECHO, myData.Mic_1_Echo);
	uart_send_cmd(CMD_MIC_1_DELAY, myData.Mic_1_Delay);
	uart_send_cmd(CMD_MIC_1_REPEAT, myData.Mic_1_Repeat);
	uart_send_cmd(CMD_MIC_1_BASS, myData.Mic_1_Bass);
	uart_send_cmd(CMD_MIC_1_MID, myData.Mic_1_Mid);
	uart_send_cmd(CMD_MIC_1_TREBLE, myData.Mic_1_Treb);
	uart_send_cmd(CMD_MIC_1_HPF, myData.Mic_1_HPF);
	if(!myData.Mic_Control_link)
	{
		uart_send_cmd(CMD_MIC_2_VOL, myData.Mic_2_Vol);
		uart_send_cmd(CMD_MIC_2_ECHO, myData.Mic_2_Echo);
		uart_send_cmd(CMD_MIC_2_DELAY, myData.Mic_2_Delay);
		uart_send_cmd(CMD_MIC_2_REPEAT, myData.Mic_2_Repeat);
		uart_send_cmd(CMD_MIC_2_BASS, myData.Mic_2_Bass);
		uart_send_cmd(CMD_MIC_2_MID, myData.Mic_2_Mid);
		uart_send_cmd(CMD_MIC_2_TREBLE, myData.Mic_2_Treb);
		uart_send_cmd(CMD_MIC_2_HPF, myData.Mic_2_HPF);
	}
	uart_send_cmd(CMD_MASTER_VOL, myData.Master_vol);
	uart_send_cmd(CMD_MIC_REVERB_VOL, myData.Mic_Reverb_Vol);
	uart_send_cmd(CMD_MIC_REVERB_TIME, myData.Mic_Reverb_Time);
	uart_send_cmd(CMD_MIC_EFFECT, myData.Mic_Effect);
	uart_send_cmd(CMD_MIC_FBC, myData.Mic_FBC);
	uart_send_cmd(CMD_MUSIC_VOL, myData.Music_Vol);
	uart_send_cmd(CMD_MUSIC_BASS, myData.Music_Bass);
	uart_send_cmd(CMD_MUSIC_MID, myData.Music_Mid);
	uart_send_cmd(CMD_MUSIC_TREBLE, myData.Music_Treb);
	uart_send_cmd(CMD_MUSIC_BASSBOOST, myData.Music_Bassboost);
	uart_send_cmd(CMD_MUSIC_ENHANCER, myData.Music_Enhancer);
	uart_send_cmd(CMD_MIC_MASTER, myData.Mic_Master);	
	uart_send_cmd(CMD_MIC_REVERB_DAMPING, myData.Mic_Reverb_Damping);
	uart_send_cmd(CMD_MIC_ECHO_LDAMP, myData.Mic_ECho_LDamping);
	uart_send_cmd(CMD_MIC_ECHO_HDAMP, myData.Mic_ECho_HDamping);
	for(i = 0; i < PEQ_BANDS_MAX_MIKE; i++)
	{
		// uart_send_cmd(BIQUAD_CMD_MIKE1_T+i, myData.filterParamsMike[i].biqType);
		// uart_send_cmd(BIQUAD_CMD_MIKE1_G+i,myData.filterParamsMike[i].dBGain);
		// uart_send_cmd(BIQUAD_CMD_MIKE1_F+i,myData.filterParamsMike[i].f0);
		// uart_send_cmd(BIQUAD_CMD_MIKE1_Q+i,myData.filterParamsMike[i].Q);
       	uart_send_cmd(CMD_MIKE_T_0+i, myData.filterParamsMike[i].biqType);
		 uart_send_cmd(CMD_MIKE_G_0+i,myData.filterParamsMike[i].dBGain);
		 uart_send_cmd(CMD_MIKE_F_0+i,myData.filterParamsMike[i].f0);
		 uart_send_cmd(CMD_MIKE_Q_0+i,myData.filterParamsMike[i].Q);
    }
	uart_send_cmd(CMD_OUTPUT, output_mode);
	uart_send_cmd(CMD_BATTERY_VALUE, getValueBatery());
	uart_send_cmd(CMD_AUTO_POWEROFF, myData.Auto_PowerOff);	
	uart_send_cmd(CMD_PANEL_SYNC, 0);	
}


