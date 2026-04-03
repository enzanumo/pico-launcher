#pragma once

typedef struct tPERSONAL_DATA PERSONAL_DATA;

void firmware_init(void);
bool firmware_writeUserSettings(const PERSONAL_DATA* personalData);
bool firmware_readWifiProfile(u32 profileIndex, void* outBuffer, u32 outBufferSize);
