/**
 * demo_check.hpp — demos that only run with a certain file on a memory card
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

/** What to do without the file; it gets a message. Does nothing at first. */
extern void (*g_onUnauthorizedDemo)(const char* message);      // @ 0x825C2AD8

/**
 * Looks on all memory cards for a package that has a file of the same name. Its content must be the
 * scrambled text. @ 0x82410420 (was nt_0420)
 */
void CheckDemoAuthorization(const char* text, const char* packageName);
