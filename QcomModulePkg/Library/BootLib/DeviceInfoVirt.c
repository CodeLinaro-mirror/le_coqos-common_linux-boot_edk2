/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>

#include "DeviceInfoVirt.h"

/** Read device info and update global device lock state.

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
  )
{
  UINT32  Crc;

  if (DevInf == NULL) {
    DEBUG ((EFI_D_ERROR, "Invalid DevInf parameter!\n"));
    return EFI_INVALID_PARAMETER;
  }

  CopyMem (DevInf, (DeviceInfoVirtT *)DevInfAddress, sizeof (DeviceInfoVirtT));

  /* verify if valid data is located at expected address */
  if (0 != AsciiStrnCmp(DevInf->Magic, DEVINF_MAGIC_STR, DEVINF_MAGIC_SIZE)) {
    DEBUG ((EFI_D_ERROR, "Invalid DevInf Magic!\n"));
    return EFI_NOT_FOUND;
  }

  Crc = CalculateCrc32 (DevInf, sizeof (DeviceInfoVirtT) - sizeof (DevInf->Crc));

  if (Crc != DevInf->Crc) {
    DEBUG ((EFI_D_ERROR, "Invalid DevInf Crc! (0x%x != 0x%x)\n", Crc, DevInf->Crc));
    return EFI_CRC_ERROR;
  }

  return EFI_SUCCESS;
}
