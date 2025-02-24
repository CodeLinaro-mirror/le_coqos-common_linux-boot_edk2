/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef DEVICEINFOVIRT_H_
#define DEVICEINFOVIRT_H_

#include <Base.h>
#include <Uefi.h>

#define DEVINF_MAGIC_STR   "_DEVINF_"
#define DEVINF_MAGIC_SIZE  8
#define SERIAL_NUM_SIZE    64

#pragma pack (1)
typedef struct DeviceInfoVirt {
  CHAR8   Magic[DEVINF_MAGIC_SIZE];
  UINT32  Reserved;
  CHAR8   SerialNumber[SERIAL_NUM_SIZE];
  UINT32  Crc;
} DeviceInfoVirtT;
#pragma pack ()

/** Read device info.

  @param[in]      DevInfAddress  Device Infor Virt location address.
  @param[in,out]  DevInf         Pointer to device info virt structure output
                                 buffer.

  @retval  EFI_SUCCESS  On success
  @retval  Other value  On error

--*/
EFI_STATUS
ReadDeviceInfo (
  IN     UINT64           DevInfAddress,
  IN OUT DeviceInfoVirtT  *DevInf
  );

#endif /* DEVICEINFOVIRT_H_ */
