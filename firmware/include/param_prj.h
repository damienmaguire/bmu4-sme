/*
 * BMU4 Open-SBox — libopeninv Parameter and Live Telemetry Table
 *
 * Every shunt resistance, voltage divider scale/offset, channel mapping,
 * and failsafe timeout is exposed here so Damien can calibrate live over
 * the USART3 WiFi/serial console without reflashing.
 */
#ifndef PARAM_PRJ_H_INCLUDED
#define PARAM_PRJ_H_INCLUDED

#define VER 0.10.A

#define CAT_SHUNT   "Shunt & Current"
#define CAT_VOLT    "Voltages & Temps"
#define CAT_SBOX    "SBox CAN & Safety"
#define CAT_TPL     "TPL & AFE Raw"

#define CANSPEEDS   "0=125k, 1=250k, 2=500k, 3=800k, 4=1M"
#define CURRSOURCES "0=CID1, 1=CID2, 2=Average"
#define ANCHANS     "0=C1_AN0, 1=C1_AN1, 2=C1_AN2, 3=C1_AN3, 4=C1_AN4, 5=C1_AN5, 6=C1_AN6, 7=C2_AN0, 8=C2_AN1, 9=C2_AN2, 10=C2_AN3, 11=C2_AN4, 12=C2_AN5, 13=C2_AN6"
#define ONOFF       "0=Off, 1=On"
#define TPLSTATES   "0=Off, 1=Wake, 2=Init, 3=Run, 4=Fault"
#define CCSMODES    "0=Disabled, 1=CAN_0x100, 2=FollowRun"

#define PARAM_LIST \
    /* --- Shunt & Current Calibration --- */ \
    PARAM_ENTRY(CAT_SHUNT, ShuntR_uOhm,   "uOhm",      10,    500,   49,    100) \
    PARAM_ENTRY(CAT_SHUNT, CurrSign,      "-1/1",      -1,    1,     1,     101) \
    PARAM_ENTRY(CAT_SHUNT, CurrOffset_mA, "mA",        -5000, 5000,  0,     102) \
    PARAM_ENTRY(CAT_SHUNT, CurrSource,    CURRSOURCES, 0,     2,     0,     103) \
    /* --- Voltage & Temp Channel Mapping + Divider Calibration --- */ \
    /* TODO(Damien): verify AN channel indices & divider scales on bench with DMM */ \
    PARAM_ENTRY(CAT_VOLT,  PackV_Chan,    ANCHANS,     0,     13,    0,     110) \
    PARAM_ENTRY(CAT_VOLT,  PackV_Scale,   "V/V",       1,     500,   100,   111) \
    PARAM_ENTRY(CAT_VOLT,  PackV_Offset,  "V",         -50,   50,    0,     112) \
    PARAM_ENTRY(CAT_VOLT,  LinkV_Chan,    ANCHANS,     0,     13,    1,     113) \
    PARAM_ENTRY(CAT_VOLT,  LinkV_Scale,   "V/V",       1,     500,   100,   114) \
    PARAM_ENTRY(CAT_VOLT,  LinkV_Offset,  "V",         -50,   50,    0,     115) \
    PARAM_ENTRY(CAT_VOLT,  DcInV_Chan,    ANCHANS,     0,     13,    2,     116) \
    PARAM_ENTRY(CAT_VOLT,  DcInV_Scale,   "V/V",       1,     500,   100,   117) \
    PARAM_ENTRY(CAT_VOLT,  DcInV_Offset,  "V",         -50,   50,    0,     118) \
    /* --- SBox CAN & Contactor Failsafe --- */ \
    PARAM_ENTRY(CAT_SBOX,  CanSpeed,      CANSPEEDS,   0,     4,     2,     130) \
    PARAM_ENTRY(CAT_SBOX,  SboxTxPeriod,  "ms",        10,    100,   10,    131) \
    PARAM_ENTRY(CAT_SBOX,  CanTimeoutMs,  "ms",        0,     5000,  500,   132) \
    PARAM_ENTRY(CAT_SBOX,  CheckCrc100,   ONOFF,       0,     1,     1,     133) \
    PARAM_ENTRY(CAT_SBOX,  Require300,    ONOFF,       0,     1,     1,     134) \
    PARAM_ENTRY(CAT_SBOX,  HvilEnable,    ONOFF,       0,     1,     1,     135) \
    PARAM_ENTRY(CAT_SBOX,  HvilActiveHi,  ONOFF,       0,     1,     1,     136) \
    PARAM_ENTRY(CAT_SBOX,  TplFailsafe,   ONOFF,       0,     1,     1,     137) \
    PARAM_ENTRY(CAT_SBOX,  TplTimeoutMs,  "ms",        50,    5000,  500,   138) \
    PARAM_ENTRY(CAT_SBOX,  PrechOverlap,  "ms",        0,     500,   50,    139) \
    PARAM_ENTRY(CAT_SBOX,  ReedEnable,    ONOFF,       0,     1,     0,     140) \
    PARAM_ENTRY(CAT_SBOX,  CcsMode,       CCSMODES,    0,     2,     0,     141) \
    /* --- Live Spot Values (Read-Only Telemetry) --- */ \
    VALUE_ENTRY(version,      "0.10.A",  2000) \
    VALUE_ENTRY(idc,          "A",       2001) \
    VALUE_ENTRY(idc_mA,       "mA",      2002) \
    VALUE_ENTRY(udc_pack,     "V",       2003) \
    VALUE_ENTRY(udc_link,     "V",       2004) \
    VALUE_ENTRY(udc_dcin,     "V",       2005) \
    VALUE_ENTRY(shunt_uV,     "uV",      2006) \
    VALUE_ENTRY(isense_raw1,  "lsb",     2007) \
    VALUE_ENTRY(isense_raw2,  "lsb",     2008) \
    VALUE_ENTRY(pga_gain1,    "x",       2009) \
    VALUE_ENTRY(ic_temp1,     "degC",    2010) \
    VALUE_ENTRY(ic_temp2,     "degC",    2011) \
    VALUE_ENTRY(tpl_state,    TPLSTATES, 2012) \
    VALUE_ENTRY(tpl_ok_cnt,   "",        2013) \
    VALUE_ENTRY(tpl_err_cnt,  "",        2014) \
    VALUE_ENTRY(tpl_crc_err,  "",        2015) \
    VALUE_ENTRY(sbox_cmd,     "hex",     2016) \
    VALUE_ENTRY(sbox_en300,   ONOFF,     2017) \
    VALUE_ENTRY(cont_state,   "bits",    2018) \
    VALUE_ENTRY(hvil_ok,      ONOFF,     2019) \
    VALUE_ENTRY(kl15_on,      ONOFF,     2020) \
    VALUE_ENTRY(failsafe_flg, "bits",    2021) \
    /* Raw AFE pin voltages in mV (152.5879 uV/LSB) for bench channel ID */ \
    VALUE_ENTRY(cid1_an0,     "mV",      2030) \
    VALUE_ENTRY(cid1_an1,     "mV",      2031) \
    VALUE_ENTRY(cid1_an2,     "mV",      2032) \
    VALUE_ENTRY(cid1_an3,     "mV",      2033) \
    VALUE_ENTRY(cid1_an4,     "mV",      2034) \
    VALUE_ENTRY(cid1_an5,     "mV",      2035) \
    VALUE_ENTRY(cid1_an6,     "mV",      2036) \
    VALUE_ENTRY(cid2_an0,     "mV",      2037) \
    VALUE_ENTRY(cid2_an1,     "mV",      2038) \
    VALUE_ENTRY(cid2_an2,     "mV",      2039) \
    VALUE_ENTRY(cid2_an3,     "mV",      2040) \
    VALUE_ENTRY(cid2_an4,     "mV",      2041) \
    VALUE_ENTRY(cid2_an5,     "mV",      2042) \
    VALUE_ENTRY(cid2_an6,     "mV",      2043) \
    /* AFE fault status registers */ \
    VALUE_ENTRY(cid1_fault1,  "hex",     2050) \
    VALUE_ENTRY(cid1_fault2,  "hex",     2051) \
    VALUE_ENTRY(cid1_fault3,  "hex",     2052) \
    VALUE_ENTRY(cid2_fault1,  "hex",     2053) \
    VALUE_ENTRY(cid2_fault2,  "hex",     2054) \
    VALUE_ENTRY(cid2_fault3,  "hex",     2055)

#endif /* PARAM_PRJ_H_INCLUDED */
