#ifndef QCP_DEMOS_H
#define QCP_DEMOS_H

/*
** Entry point of the QCustomPlot-style demo tab content. The shell in
** main.c calls this once per frame between mu_begin and mu_end.
*/

#include "microui.h"

void qcp_demo_ui(mu_Context *ctx);

#endif