#pragma once

#include <stdbool.h>

void ledSet(bool on);
void ledBlinkStart(void);
void ledBlinkUpdate(void);
void ledFlash(int count);
