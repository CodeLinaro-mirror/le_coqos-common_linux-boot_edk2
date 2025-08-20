/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <Library/AndroidBootMisc.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DevicePathLib.h>
#include <Uefi/UefiSpec.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/PartitionInfo.h>

/**
  Finds Android misc partition based on predefined partition type GUID.
**/
EFI_DEVICE_PATH_PROTOCOL *
GetMiscDevicePath (
  VOID
  )
{
  EFI_STATUS                   Status;
  UINTN                        Index;
  UINTN                        PartitionsCount;
  EFI_HANDLE                   *PartitionHandles;
  EFI_PARTITION_INFO_PROTOCOL  *PartitionInfo;
  EFI_DEVICE_PATH_PROTOCOL     *MiscPartitionPath = NULL;
  EFI_GUID                     MiscPartitionType = gEfiMiscPartitionGuid;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiPartitionInfoProtocolGuid,
                  NULL,
                  &PartitionsCount,
                  &PartitionHandles
                );

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to locate partition info protocol\n"));
    return NULL;
  }

  for (Index = 0; Index < PartitionsCount; Index++) {

    Status = gBS->OpenProtocol (
                    PartitionHandles[Index],
                    &gEfiPartitionInfoProtocolGuid,
                    (VOID**)&PartitionInfo,
                    gImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                  );

    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_INFO, "%u: failed to open partition info protocol\n",
              Index));
      goto NextPart;
    }

    if (PartitionInfo->Type != PARTITION_TYPE_GPT) {
      DEBUG ((DEBUG_INFO, "%u: partition is not GPT type\n", Index));
      goto NextPart;
    }

    if (CompareGuid (&PartitionInfo->Info.Gpt.PartitionTypeGUID,
                     &MiscPartitionType)) {
      DEBUG ((DEBUG_INFO, "%u: Android misc partition found: %s\n",
              Index, PartitionInfo->Info.Gpt.PartitionName));

      MiscPartitionPath = DevicePathFromHandle (PartitionHandles[Index]);

      gBS->CloseProtocol (
             PartitionHandles[Index],
             &gEfiPartitionInfoProtocolGuid,
             gImageHandle,
             NULL
           );
      break;
    } else {
      DEBUG ((DEBUG_INFO, "%u: %s\n",
              Index, PartitionInfo->Info.Gpt.PartitionName));
      goto NextPart;
    }

NextPart:
    gBS->CloseProtocol (
           PartitionHandles[Index],
           &gEfiPartitionInfoProtocolGuid,
           gImageHandle,
           NULL
         );
  }

  return MiscPartitionPath;
}
