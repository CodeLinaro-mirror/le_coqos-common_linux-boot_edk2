/*
 * This is from the Android Project,
 * Repository: https://android.googlesource.com/hardware/interfaces
 * File: boot/1.1/default/boot_control/include/private/boot_control_definition.h
 *
 * Copyright (C) 2008 The Android Open Source Project
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
/*
 * Changes from Qualcomm Technologies, Inc. are provided under the following license:
 *
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __ANDROID_BOOT_CTL_H__
#define __ANDROID_BOOT_CTL_H__

#define BOOT_CTRL_MAGIC   0x42414342
#define BOOT_CTRL_VERSION 1
#define BOOT_SLOTS_COUNT  2
#define BOOT_MAX_PRIORITY 15
#define BOOT_MAX_TRIES    7
#define BOOT_MAX_RECOVERY_TRIES 7

#pragma pack(1)

typedef struct {
  UINT8 Priority : 4;
  UINT8 TriesRemaining : 3;
  UINT8 SuccessfulBoot : 1;
  UINT8 VerityCorrupted : 1;
  UINT8 Reserved : 7;
} SLOT_METADATA;

typedef struct {
  CHAR8 SlotSuffix[4];
  UINT32 Magic;
  UINT8 Version;
  UINT8 NbSlot : 3;
  UINT8 RecoveryTriesRemaining : 3;
  UINT8 MergeStatus : 3;
  UINT8 Reserved0[1];
  SLOT_METADATA SlotInfo[4];
  UINT8 Reserved1[8];
  UINT32 Crc32Le;
} BOOT_CONTROL;

#pragma pack()

#define BOOT_CTRL_CRC_SIZE (sizeof(BOOT_CONTROL) - sizeof(UINT32))

#endif /* __ANDROID_BOOT_CTL_H__ */
