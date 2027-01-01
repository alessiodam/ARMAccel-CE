#include "disk.h"
#include <armaccel.h>
#include <string.h>

#define READ_SECTORS 0x28
#define WRITE_SECTORS 0x2A
#define TRIES 3
#define FIRST_DATA_SECTOR 0x1000u
#define DIRECTORY_ENTRY 32
#define NAME_SIZE 11
#define FIRST_CLUSTER 2
#define UF2_MAGIC_START 0x0A324655
#define UF2_MAGIC_SECOND 0x9E5D5157
#define UF2_MAGIC_END 0x0AB16F30
#define UF2_HEADER 32
#define UF2_END_AT 508

static uint8_t sector[SECTOR];

static bool transfer(uint8_t op, uint16_t address, uint8_t *buffer)
{
  const uint8_t cdb[10] = {op, 0, 0, 0, address >> 8, address & 0xFF, 0, 0, 1, 0};

  for (uint8_t tries = 0; tries < TRIES; tries++)
    if (armaccel_command(cdb, op == READ_SECTORS, buffer, SECTOR)) return true;
  return false;
}

static uint16_t le16(unsigned at)
{ return sector[at] | sector[at + 1] << 8; }

static bool is_boot_sector(void)
{ return sector[510] == 0x55 && sector[511] == 0xAA && sector[13] == 1; }

static uint16_t find_info_cluster(void)
{
  for (unsigned at = 0; at < SECTOR; at += DIRECTORY_ENTRY)
    if (!memcmp(sector + at, "INFO_UF2TXT", NAME_SIZE)) return le16(at + 26);
  return 0;
}

bool disk_is_known(void)
{
  uint16_t root, data, cluster;

  if (!transfer(READ_SECTORS, 0, sector) || !is_boot_sector()) return false;
  root = le16(14) + sector[16] * le16(22);
  data = root + le16(17) / (SECTOR / DIRECTORY_ENTRY);
  if (!transfer(READ_SECTORS, root, sector)) return false;
  cluster = find_info_cluster();
  return cluster >= FIRST_CLUSTER && transfer(READ_SECTORS, data + cluster - FIRST_CLUSTER, sector) &&
         !memcmp(sector, "UF2 Bootloader", 14);
}

bool disk_write_block(uint16_t block, uint16_t number, uint16_t count, const uint8_t *data, unsigned size)
{
  const uint32_t header[UF2_HEADER / 4] = {
      UF2_MAGIC_START, UF2_MAGIC_SECOND, 0, APP_START + (uint32_t)block * BLOCK, BLOCK, number, count, 0};
  const uint32_t end = UF2_MAGIC_END;

  memset(sector, 0, SECTOR);
  memcpy(sector, header, UF2_HEADER);
  memset(sector + UF2_HEADER, 0xFF, BLOCK);
  if (size) memcpy(sector + UF2_HEADER, data, size);
  memcpy(sector + UF2_END_AT, &end, sizeof end);
  return transfer(WRITE_SECTORS, FIRST_DATA_SECTOR + number, sector);
}
