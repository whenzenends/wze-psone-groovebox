/* WhenZenEnds intro (the PS1 version of the WZE intro video). */
#pragma once

/* Plays the 4.7 s intro with its soundtrack. any_button() is polled once per
 * frame; a press after the first 0.5 s skips the rest. */
void intro_run(int (*any_button)(void));
