// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Where a run that nobody plays has come to, in run-at.txt on the card, so that it goes on after a mission that stops the app;
// and its results, a line for each mission, in run-result.txt. Used by run.c and by the start of the app (main.c).
#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
int  f_run_at(char* name, int room);          // the mission in work when the app stopped, or -1; its name if room is not 0
void f_run_at_set(int mission, const char* name);  // -1: the run is over
bool f_run_goes_on(void);                     // after a crash: true if a run is in work and has not stopped the app too often
void f_run_result(const char* format, ...) __attribute__((format(printf, 1, 2)));  // also in the log
#ifdef __cplusplus
}
#endif
