// StartupCheck.h
// Makes sure BiFrost is registered to start on Windows boot and that the entry is enabled.
// Self-heals both the Run key and the StartupApproved override every time it's called.
#pragma once

void EnsureStartup();
extern bool StartedFromBoot;