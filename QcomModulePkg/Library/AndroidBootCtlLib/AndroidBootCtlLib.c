/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <IndustryStandard/AndroidBootCtl.h>

#include <Library/AndroidBootCtlLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Uefi/UefiSpec.h>
#include <Library/UefiBootServicesTableLib.h>


#include <Protocol/BlockIo.h>

/* AB data is located on misc partition at 2KB offset */
#define AB_DATA_OFFSET         2048

/**
  Generate default boot control structure with slot A as highest priority

  @param[in]    AndroidBootCtl   The pointer to Android Boot Control structure copied into RAM.

**/
STATIC
VOID
GenerateBootCtl (
  IN  BOOT_CONTROL            *AndroidBootCtl
  )
{
  ASSERT (AndroidBootCtl != NULL);
  DEBUG ((DEBUG_WARN, "Generate new boot control structure\n"));

  if (AndroidBootCtl == NULL) {
    DEBUG ((DEBUG_ERROR, "Invalid Android boot control\n"));
    return;
  }

  SetMem ((VOID *)AndroidBootCtl, sizeof(BOOT_CONTROL), 0);

  AndroidBootCtl->SlotSuffix[0] = '_';
  AndroidBootCtl->SlotSuffix[1] = 'a';
  AndroidBootCtl->SlotSuffix[2] = '\0';
  AndroidBootCtl->SlotSuffix[3] = '\0';

  AndroidBootCtl->Magic = BOOT_CTRL_MAGIC;
  AndroidBootCtl->Version = BOOT_CTRL_VERSION;
  AndroidBootCtl->NbSlot = BOOT_SLOTS_COUNT;
  AndroidBootCtl->RecoveryTriesRemaining = BOOT_MAX_RECOVERY_TRIES;
  AndroidBootCtl->MergeStatus = 0;

  AndroidBootCtl->SlotInfo[0].Priority = BOOT_MAX_PRIORITY;
  AndroidBootCtl->SlotInfo[0].SuccessfulBoot = 0;
  AndroidBootCtl->SlotInfo[0].TriesRemaining = BOOT_MAX_TRIES;
  AndroidBootCtl->SlotInfo[0].VerityCorrupted = 0;

  AndroidBootCtl->SlotInfo[1].Priority = BOOT_MAX_PRIORITY - 1;
  AndroidBootCtl->SlotInfo[1].SuccessfulBoot = 0;
  AndroidBootCtl->SlotInfo[1].TriesRemaining = BOOT_MAX_TRIES;
  AndroidBootCtl->SlotInfo[1].VerityCorrupted = 0;

  AndroidBootCtl->Crc32Le = CalculateCrc32 ((UINT8 *)AndroidBootCtl, BOOT_CTRL_CRC_SIZE);
}

/**
  Handle A/B bootloader state machine as specified here:
  https://source.android.com/devices/tech/ota/ab/ab_implement

  The caller must ensure AndroidBootCtl structure is synced back into non-volatile memory
  in case BootFlagsUpdated is set true.

  @param[in]    AndroidBootCtl   The pointer to Android Boot Control structure copied into RAM.
  @param[out]   SlotIndex        Slot to be used to boot the system.
  @param[out]   BootFlagsUpdated Tells if boot control structure was updated

  @retval EFI_SUCCESS            The proper slot was found.
  @retval EFI_NOT_FOUND          There is no valid slot to use.

**/
STATIC
EFI_STATUS
HandleAndroidBootCtl (
  IN  BOOT_CONTROL            *AndroidBootCtl,
  OUT UINT8                   *SlotIndex,
  OUT BOOLEAN                 *BootFlagsUpdated
  )
{
  UINT8                       LoopCount;
  UINT8                       MaxPriority;
  BOOLEAN                     FlagsUpdated = FALSE;
  BOOLEAN                     FlagsCorrupted = FALSE;
  UINT32                      Crc32Verify;

  ASSERT (AndroidBootCtl != NULL);
  ASSERT (SlotIndex != NULL);

  if (AndroidBootCtl == NULL) {
    DEBUG ((DEBUG_ERROR, "Invalid Android boot control\n"));
    return EFI_INVALID_PARAMETER;
  }

  if (SlotIndex == NULL) {
    DEBUG ((DEBUG_ERROR, "Invalid SlotIndex parameter\n"));
    return EFI_INVALID_PARAMETER;
  }

  // if magic or crc is wrong generate new boot ctrl structure
  if (AndroidBootCtl->Magic != BOOT_CTRL_MAGIC) {
    DEBUG ((DEBUG_ERROR, "Wrong boot magic detected: 0x%08x\n", AndroidBootCtl->Magic));
    FlagsCorrupted = TRUE;
  } else {
    Crc32Verify = CalculateCrc32 ((UINT8 *)AndroidBootCtl, BOOT_CTRL_CRC_SIZE);
    if (Crc32Verify != AndroidBootCtl->Crc32Le) {
      FlagsCorrupted = TRUE;
      DEBUG ((DEBUG_ERROR, "Invalid checksum detected: 0x%08x, calculated 0x%08x\n",
        AndroidBootCtl->Crc32Le, Crc32Verify));
    }
  }

  if (FlagsCorrupted) {
    if (!FeaturePcdGet(PcdEnableAndroidBootCtlHeaderRecovery)) {
      // In case recovery disabled, just always boot from first slot.
      *BootFlagsUpdated = FALSE;
      *SlotIndex = 0;
      return EFI_SUCCESS;
    }
    GenerateBootCtl (AndroidBootCtl);
    FlagsUpdated = TRUE;
  } else {
    if (AndroidBootCtl->Version != BOOT_CTRL_VERSION) {
      DEBUG ((DEBUG_WARN, "Incompatible boot ctrl version detected: 0x%02x\n",
        AndroidBootCtl->Version));
    }
  }

  while (TRUE) {
    //Choose valid slot with highest priority
    MaxPriority = 0;
    for (LoopCount = 0; LoopCount < BOOT_SLOTS_COUNT; ++LoopCount) {
      if (AndroidBootCtl->SlotInfo[LoopCount].Priority > MaxPriority) {
        MaxPriority = AndroidBootCtl->SlotInfo[LoopCount].Priority;
        *SlotIndex = LoopCount;
      }
    }

    //One or more valid slots?
    if (MaxPriority == 0) {
      //Error: Enter bootloader recover mode (if applicable)
      DEBUG ((DEBUG_ERROR, "AndroidBootCtlLib: No valid slot found!\n"));
      return EFI_NOT_FOUND;
    }

    DEBUG ((DEBUG_INFO | DEBUG_LOAD, "AndroidBootCtlLib: Choosing slot %u with priority %u\n",
              *SlotIndex, MaxPriority));

    //Boot succeeds?
    if (AndroidBootCtl->SlotInfo[*SlotIndex].SuccessfulBoot != 0) {
      //Load next stage from active slot and boot
      break;
    }

    DEBUG ((DEBUG_INFO | DEBUG_LOAD,
              "AndroidBootCtlLib: Slot %u has SuccessfulBoot flag set to false. TriesRemaining = %u. ",
              *SlotIndex, AndroidBootCtl->SlotInfo[*SlotIndex].TriesRemaining
    ));

    //Retry count > 0?
    if (AndroidBootCtl->SlotInfo[*SlotIndex].TriesRemaining > 0) {
      //Decrement retry count
      DEBUG ((DEBUG_WARN | DEBUG_LOAD, "Decrementing.\n"));
      AndroidBootCtl->SlotInfo[*SlotIndex].TriesRemaining--;
      FlagsUpdated = TRUE;
      //Load next stage from active slot and boot
      break;
    }

    DEBUG ((DEBUG_WARN | DEBUG_LOAD, "Marking slot as invalid.\n"));

    //Mark slot as invalid
    AndroidBootCtl->SlotInfo[*SlotIndex].Priority = 0;
    FlagsUpdated = TRUE;
  }

  // set boot slot prefix and recalculate crc only if something has changed in
  // boot control structure
  if (FlagsUpdated) {
    AndroidBootCtl->SlotSuffix[0] = '_';
    AndroidBootCtl->SlotSuffix[2] = '\0';
    AndroidBootCtl->SlotSuffix[3] = '\0';

    if(SlotIndex == 0) {
      AndroidBootCtl->SlotSuffix[1] = 'a';
    } else {
      AndroidBootCtl->SlotSuffix[1] = 'b';
    }

    AndroidBootCtl->Crc32Le = CalculateCrc32 ((UINT8 *)AndroidBootCtl, BOOT_CTRL_CRC_SIZE);
  }

  *BootFlagsUpdated = FlagsUpdated;

  return EFI_SUCCESS;
}

INTN
GetAndroidBootSlotIndex (
  IN EFI_DEVICE_PATH_PROTOCOL       *MiscPartition
  )
{
  EFI_STATUS                    Status;
  EFI_HANDLE                    Handle;
  EFI_BLOCK_IO_PROTOCOL         *BlockIo;
  UINT8                         *Buff;
  UINTN                         BuffSize;
  UINT8                         SlotIndex;
  BOOLEAN                       WriteBack = FALSE;

  Status = gBS->LocateDevicePath (&gEfiDevicePathProtocolGuid,
                                  &MiscPartition, &Handle);
  ASSERT_EFI_ERROR(Status);

  Status = gBS->OpenProtocol (
                    Handle,
                    &gEfiBlockIoProtocolGuid,
                    (VOID **) &BlockIo,
                    gImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                  );

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to open misc partition %r\n", Status));
    return -1;
  }

  BuffSize = ALIGN_VALUE (sizeof(BOOT_CONTROL) + AB_DATA_OFFSET,
               BlockIo->Media->BlockSize);

  Buff = AllocateZeroPool (BuffSize);
  ASSERT (Buff != NULL);

  Status = BlockIo->ReadBlocks (
                        BlockIo,
                        BlockIo->Media->MediaId,
                        0,
                        BuffSize,
                        Buff
                      );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to read BootCtl header: %r\n", Status));
    FreePool (Buff);
    return -1;
  }

  Status = HandleAndroidBootCtl ((VOID *)&Buff[AB_DATA_OFFSET], &SlotIndex, &WriteBack);
  if (EFI_ERROR (Status)) {
    FreePool (Buff);
    return -1;
  }

  if (WriteBack == TRUE) {
    Status = BlockIo->WriteBlocks (
                          BlockIo,
                          BlockIo->Media->MediaId,
                          0,
                          BuffSize,
                          Buff
                        );
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "Failed to write BootCtl header: %r\n", Status));
    }
  }

  gBS->CloseProtocol (
           Handle,
           &gEfiBlockIoProtocolGuid,
           gImageHandle,
           NULL
         );

  FreePool (Buff);
  return (INTN)SlotIndex;
}

EFI_STATUS
GetAndroidBootSlotInfo (
  IN EFI_DEVICE_PATH_PROTOCOL  *MiscPartition,
  IN INTN                      SlotIndex,
  IN OUT SLOT_METADATA         *SlotData
  )
{
  EFI_STATUS             Status;
  EFI_HANDLE             Handle;
  EFI_BLOCK_IO_PROTOCOL  *BlockIo;
  UINT8                  *Buff;
  UINTN                  BuffSize;
  BOOT_CONTROL           *AndroidBootCtl = NULL;

  if (SlotIndex != 0 && SlotIndex != 1) {
    DEBUG ((DEBUG_ERROR, "Invalid slot index %d\n", SlotIndex));
    return EFI_INVALID_PARAMETER;
  }

  if (SlotData == NULL) {
    DEBUG ((DEBUG_ERROR, "Invalid SlotData parameter\n"));
    return EFI_INVALID_PARAMETER;
  }

  Status = gBS->LocateDevicePath (&gEfiDevicePathProtocolGuid,
                                  &MiscPartition, &Handle);
  ASSERT_EFI_ERROR(Status);

  Status = gBS->OpenProtocol (
                    Handle,
                    &gEfiBlockIoProtocolGuid,
                    (VOID **) &BlockIo,
                    gImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                  );

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to open misc partition %r\n", Status));
    return Status;
  }

  BuffSize = ALIGN_VALUE (sizeof(BOOT_CONTROL) + AB_DATA_OFFSET,
               BlockIo->Media->BlockSize);

  Buff = AllocateZeroPool (BuffSize);
  ASSERT (Buff != NULL);

  Status = BlockIo->ReadBlocks (
                        BlockIo,
                        BlockIo->Media->MediaId,
                        0,
                        BuffSize,
                        Buff
                      );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to read BootCtl header: %r\n", Status));
    FreePool (Buff);
    return Status;
  }

  AndroidBootCtl = (BOOT_CONTROL *) &Buff[AB_DATA_OFFSET];
  CopyMem (SlotData, &AndroidBootCtl->SlotInfo[SlotIndex], sizeof(SLOT_METADATA));

  gBS->CloseProtocol (
           Handle,
           &gEfiBlockIoProtocolGuid,
           gImageHandle,
           NULL
         );

  FreePool (Buff);
  return EFI_SUCCESS;
}

EFI_STATUS
SetAndroidBootSlotUnbootable (
  IN EFI_DEVICE_PATH_PROTOCOL  *MiscPartition,
  IN INTN                      SlotIndex
  )
{
  EFI_STATUS                    Status;
  EFI_HANDLE                    Handle;
  EFI_BLOCK_IO_PROTOCOL         *BlockIo;
  UINT8                         *Buff;
  UINTN                         BuffSize;
  BOOT_CONTROL                  *AndroidBootCtl = NULL;

  if (MiscPartition == NULL) {
    DEBUG ((DEBUG_ERROR, "Invalid misc partition path\n"));
    return EFI_INVALID_PARAMETER;
  }
  if (SlotIndex != 0 && SlotIndex != 1) {
    DEBUG ((DEBUG_ERROR, "Invalid slot index %d\n", SlotIndex));
    return EFI_INVALID_PARAMETER;
  }

  Status = gBS->LocateDevicePath (&gEfiDevicePathProtocolGuid,
                                  &MiscPartition, &Handle);

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to locate misc device path %r\n", Status));
    return Status;
  }

  Status = gBS->OpenProtocol (
                    Handle,
                    &gEfiBlockIoProtocolGuid,
                    (VOID **) &BlockIo,
                    gImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                  );

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to open misc partition %r\n", Status));
    return Status;
  }

  BuffSize = ALIGN_VALUE (sizeof(BOOT_CONTROL) + AB_DATA_OFFSET,
               BlockIo->Media->BlockSize);

  Buff = AllocateZeroPool (BuffSize);
  if (Buff == NULL) {
    DEBUG ((DEBUG_ERROR, "Failed to allocate buffer for reading misc\n"));
    Status = EFI_BUFFER_TOO_SMALL;
    goto EXIT;
  }

  Status = BlockIo->ReadBlocks (
                        BlockIo,
                        BlockIo->Media->MediaId,
                        0,
                        BuffSize,
                        Buff
                      );

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to read BootCtl header: %r\n", Status));
    goto EXIT;
  }

  AndroidBootCtl = (BOOT_CONTROL *) &Buff[AB_DATA_OFFSET];
  AndroidBootCtl->SlotInfo[SlotIndex].Priority = 0;
  AndroidBootCtl->SlotInfo[SlotIndex].SuccessfulBoot = 0;
  AndroidBootCtl->SlotInfo[SlotIndex].TriesRemaining = 0;
  AndroidBootCtl->Crc32Le = CalculateCrc32 ((UINT8 *)AndroidBootCtl, BOOT_CTRL_CRC_SIZE);

  Status = BlockIo->WriteBlocks (
                        BlockIo,
                        BlockIo->Media->MediaId,
                        0,
                        BuffSize,
                        Buff
                      );

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to write BootCtl header: %r\n", Status));
    goto EXIT;
  }

EXIT:
  gBS->CloseProtocol (
           Handle,
           &gEfiBlockIoProtocolGuid,
           gImageHandle,
           NULL
         );

  if (Buff != NULL) {
    FreePool (Buff);
  }

  return Status;
}
