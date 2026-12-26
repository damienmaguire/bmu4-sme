/*
 * BMU4 Open-SBox — libopeninv Terminal Commands (USART3 / ESP8266 WiFi)
 */
#include "errormessage.h"
#include "hwdefs.h"
#include "my_fp.h"
#include "my_string.h"
#include "param_save.h"
#include "params.h"
#include "printf.h"
#include "terminal.h"
#include "terminalcommands.h"
#include <libopencm3/stm32/desig.h>

static void LoadDefaults(Terminal *t, char *arg);
static void GetAll(Terminal *t, char *arg);
static void PrintList(Terminal *t, char *arg);
static void PrintAtr(Terminal *t, char *arg);
static void PrintSerial(Terminal *t, char *arg);
static void PrintErrors(Terminal *t, char *arg);

extern const TERM_CMD TermCmds[] = {
    {"set",      TerminalCommands::ParamSet},
    {"get",      TerminalCommands::ParamGet},
    {"flag",     TerminalCommands::ParamFlag},
    {"stream",   TerminalCommands::ParamStream},
    {"defaults", LoadDefaults},
    {"all",      GetAll},
    {"list",     PrintList},
    {"atr",      PrintAtr},
    {"save",     TerminalCommands::SaveParameters},
    {"load",     TerminalCommands::LoadParameters},
    {"json",     TerminalCommands::PrintParamsJson},
    {"can",      TerminalCommands::MapCan},
    {"serial",   PrintSerial},
    {"errors",   PrintErrors},
    {"reset",    TerminalCommands::Reset},
    {NULL, NULL}
};

static void PrintList(Terminal *t, char *arg) {
    (void)arg;
    fprintf(t, "Available parameters and values\r\n");
    for (uint32_t idx = 0; idx < Param::PARAM_LAST; idx++) {
        const Param::Attributes *pAtr = Param::GetAttrib((Param::PARAM_NUM)idx);
        if ((Param::GetFlag((Param::PARAM_NUM)idx) & Param::FLAG_HIDDEN) == 0) {
            fprintf(t, "%s [%s]\r\n", pAtr->name, pAtr->unit);
        }
    }
}

static void PrintAtr(Terminal *t, char *arg) {
    (void)arg;
    fprintf(t, "Parameter attributes\r\n");
    fprintf(t, "Name\t\tmin - max [default]\r\n");
    for (uint32_t idx = 0; idx < Param::PARAM_LAST; idx++) {
        const Param::Attributes *pAtr = Param::GetAttrib((Param::PARAM_NUM)idx);
        if ((Param::GetType((Param::PARAM_NUM)idx) == Param::TYPE_PARAM ||
             Param::GetType((Param::PARAM_NUM)idx) == Param::TYPE_TESTPARAM) &&
            (Param::GetFlag((Param::PARAM_NUM)idx) & Param::FLAG_HIDDEN) == 0) {
            fprintf(t, "%s\t\t%f - %f [%f]\r\n",
                    pAtr->name, pAtr->min, pAtr->max, pAtr->def);
        }
    }
}

static void LoadDefaults(Terminal *t, char *arg) {
    (void)arg;
    Param::LoadDefaults();
    fprintf(t, "Defaults loaded\r\n");
}

static void GetAll(Terminal *t, char *arg) {
    (void)arg;
    for (uint32_t idx = 0; idx < Param::PARAM_LAST; idx++) {
        const Param::Attributes *pAtr = Param::GetAttrib((Param::PARAM_NUM)idx);
        fprintf(t, "%s\t\t%f\r\n", pAtr->name, Param::Get((Param::PARAM_NUM)idx));
    }
}

static void PrintSerial(Terminal *t, char *arg) {
    (void)arg;
    fprintf(t, "%X%X%X\r\n", DESIG_UNIQUE_ID2, DESIG_UNIQUE_ID1, DESIG_UNIQUE_ID0);
}

static void PrintErrors(Terminal *t, char *arg) {
    (void)t;
    (void)arg;
    ErrorMessage::PrintAllErrors();
}
