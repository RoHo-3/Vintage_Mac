#include <stdio.h>
#include "chrome.h"
#include "files.h"
int celCalls, goalMetCalls;
Boolean Bar_IsOpen(void){return 0;} Boolean Button(void){return 0;} void DrawMenuBar(void){}
void Cel_Goal(const unsigned char*d){celCalls++; printf("  Cel_Goal at tick\n");}
void Stats_DocumentChanging(void){} void Stats_GoalMet(void){goalMetCalls++;} void Stats_NoteWords(long n){}
void Stats_Pause(void){} void Stats_Tick(unsigned long t){}
Boolean Bar_IsHelp(void){return 0;} Boolean Bar_IsViewing(void){return 0;}
