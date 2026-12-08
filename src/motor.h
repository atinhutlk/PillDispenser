#include <stdbool.h>

bool calibrateMotor(void);
void moveOneSlot(void);
bool findOpening(unsigned completedSlots);
bool leaveOpening(void);
bool enterOpening(void);
void alignUsedSlot(unsigned completedSlots);
void stopMotor(void);
