/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __ANDROID_BOOT_MISC_H__
#define __ANDROID_BOOT_MISC_H__

#include <Uefi/UefiBaseType.h>
#include <Protocol/DevicePath.h>

/**
  Finds Android misc partition based on partition type GUID.
**/
EFI_DEVICE_PATH_PROTOCOL *
GetMiscDevicePath (
  VOID
  );

#endif /* __ANDROID_BOOT_MISC_H__ */
