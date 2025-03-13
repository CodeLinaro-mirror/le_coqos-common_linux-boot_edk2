/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __ANDROID_BOOT_CTL_LIB_H__
#define __ANDROID_BOOT_CTL_LIB_H__

#include <IndustryStandard/AndroidBootCtl.h>

#include <Uefi/UefiBaseType.h>
#include <Protocol/DevicePath.h>

/**
  Handle A/B bootloader state machine as specified here:
  https://source.android.com/devices/tech/ota/ab/ab_implement

  Handles state of Android Boot control structure on given partition or
  block device and updates boot counter when it is necessary.

  @param[in]    MiscPartition   The pointer to misc partition device path .

  @retval   Return slot index otherwise -1 in case of critical error.

**/

INTN
GetAndroidBootSlotIndex (
  IN EFI_DEVICE_PATH_PROTOCOL       *MiscPartition
  );

/** Read selected slot information from misc partition. Currently successful
    state is provided.

  @param[in]      MiscPartition      The pointer to misc partition device path.
  @param[in]      SlotIndex          Slot index 0 or 1.
  @param[in,out]  SlotData           The pointer to buffer to store slot data.

  @retval  EFI_SUCCESSFUL  On success.
  @retval  Other value     Error

--*/
EFI_STATUS
GetAndroidBootSlotInfo (
  IN EFI_DEVICE_PATH_PROTOCOL  *MiscPartition,
  IN INTN                      SlotIndex,
  IN OUT SLOT_METADATA         *SlotData
  );

/** Set selected slot is unbootable and store information in misc partition.

  @param[in]      MiscPartition      The pointer to misc partition device path.
  @param[in]      SlotIndex          Slot index 0 or 1.

  @retval  EFI_SUCCESSFUL  On success.
  @retval  Other value     Error

--*/
EFI_STATUS
SetAndroidBootSlotUnbootable (
  IN EFI_DEVICE_PATH_PROTOCOL  *MiscPartition,
  IN INTN                      SlotIndex
  );

#endif /* __ANDROID_BOOT_CTL_LIB_H__ */
