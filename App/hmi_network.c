#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "systick.h"
#include "delay.h"
#include "lcd_drv.h"
#include "RTT_Debug.h"
#include "hmi_common.h"

extern AsciiFontDesc_t g_fontAscii30x60;
extern ChineseFontDesc_t g_fontChineseconnecting24x24;
extern ChineseFontDesc_t g_fontChineseconnectFail24x24;
extern ChineseFontDesc_t g_fontChineseconnectSucess24x24;
#define NWK_STATE_TEXT_POS_X        	50
#define NWK_STATE_TEXT_POS_Y        	150

static void DisplayNwkState()
{

}

void DisplayNwkStatePage(void)
{
	DisplayStatusBar();
	DisplayNwkState();
}
