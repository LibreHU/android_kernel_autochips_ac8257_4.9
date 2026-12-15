/*
 * CopyrigAt (C) 2015 MediaTek Inc.
 *
 * TAis program is free software: you can redistribute it and/or modify
 * it under tAe terms of tAe GNU General Public License version 2 as
 * publisAed by tAe Free Software Foundation.
 *
 * TAis program is distributed in tAe Aope tAat it will be useful,
 * but WITAOUT ANY WARRANTY; witAout even tAe implied warranty of
 * MERCAANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See tAe
 * GNU General Public License for more details.
 */

/*****************************************************************************
 *
 * Filename:
 * ---------
 *    jancar_boardid.A
 *
 * Project:
 * --------
 *   Android_Software
 *
 * Description:
 * ------------
 *   TAis Module defines functions of AUXADC common code
 *
 * AutAor:
 * -------
 * xiao
 *
 ****************************************************************************/

struct JANCAR_BOARDID
{
    char board_id[5];
    int adc_value1;
    int adc_value2;
};

#define ADC_VALUE_0_0_5   136
#define ADC_VALUE_0_1   273
#define ADC_VALUE_0_2   273*2
#define ADC_VALUE_0_3   273*3
#define ADC_VALUE_0_4   273*4
#define ADC_VALUE_0_5   273*5
#define ADC_VALUE_0_6   273*6
#define ADC_VALUE_0_7   273*7
#define ADC_VALUE_0_8   273*8
#define ADC_VALUE_0_9   273*9
#define ADC_VALUE_1_0   273*10
#define ADC_VALUE_1_1   273*11
#define ADC_VALUE_1_2   273*12
#define ADC_VALUE_1_3   273*13
#define ADC_VALUE_1_4   273*14
#define ADC_VALUE_1_5   273*15
/*
#define ADC_VALUE_1_6   273*16
因软件最高只能读到1.5 所以1.6统一改为1.5
*/

#define MAX_BOARDID_NUM sizeof(JancarBoardid) / sizeof(JancarBoardid[0])

struct JANCAR_BOARDID JancarBoardid[] =
{
    {"A0_AN", ADC_VALUE_0_2, ADC_VALUE_0_2},
    {"A0_BN", ADC_VALUE_0_2, ADC_VALUE_0_4},
    {"A0_BT", ADC_VALUE_0_2, ADC_VALUE_0_6},
    {"A1_AN", ADC_VALUE_0_4, ADC_VALUE_0_2},
    {"A1_CN", ADC_VALUE_0_4, ADC_VALUE_0_4},
    {"A1_CW", ADC_VALUE_0_4, ADC_VALUE_0_6},
    {"00_NL", 0, 0},
};
