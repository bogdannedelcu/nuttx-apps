/****************************************************************************
 * apps/system/nandtool/nandtool_main.c
 *
 * Sentai-RT1176 NAND raw-page tool.
 *
 * Issues the SENTAINANDIOC_* ioctls (see boards/.../include/sentai_nand.h)
 * so the chip-level read/program/erase paths can be exercised from the
 * NSH shell, independent of any filesystem on top.  Useful when bringing
 * up LevelX / FileX / FTL: lets us tell the difference between a
 * filesystem-layer bug and a chip-level bug.
 *
 * SPDX-License-Identifier: Apache-2.0
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/time.h>

#include <arch/board/sentai_nand.h>

#define DEV_PATH "/dev/nandctl"

static int open_dev(void)
{
  int fd = open(DEV_PATH, O_RDWR);
  if (fd < 0)
    {
      fprintf(stderr, "open %s: %s\n", DEV_PATH, strerror(errno));
    }
  return fd;
}

static int do_id(void)
{
  int fd = open_dev();
  if (fd < 0)
    {
      return 1;
    }
  struct sentai_nand_jedec_s id;
  int rc = ioctl(fd, SENTAINANDIOC_JEDEC_ID, (unsigned long)&id);
  close(fd);
  if (rc < 0)
    {
      fprintf(stderr, "JEDEC ID ioctl failed: %d\n", rc);
      return 2;
    }
  printf("JEDEC ID: %02x %02x %02x\n",
         id.manufacturer, id.device, id.extra);
  return 0;
}

static int do_read(int argc, char **argv)
{
  if (argc < 1)
    {
      fprintf(stderr, "usage: nandtool read <page> [<size>]\n");
      return 1;
    }
  uint32_t page = (uint32_t)strtoul(argv[0], NULL, 0);
  uint32_t size = (argc >= 2) ?
      (uint32_t)strtoul(argv[1], NULL, 0) : SENTAI_NAND_PAGE_RAW_SIZE;
  if (size > SENTAI_NAND_PAGE_RAW_SIZE)
    {
      fprintf(stderr, "size %u > max %u\n",
              (unsigned)size, (unsigned)SENTAI_NAND_PAGE_RAW_SIZE);
      return 1;
    }
  static uint8_t buf[SENTAI_NAND_PAGE_RAW_SIZE];
  memset(buf, 0xa5, sizeof(buf));

  int fd = open_dev();
  if (fd < 0)
    {
      return 2;
    }
  struct sentai_nand_rawpage_s r =
    { .page = page, .size = size, .buf = buf };
  int rc = ioctl(fd, SENTAINANDIOC_RAWPAGE_READ, (unsigned long)&r);
  close(fd);
  if (rc < 0)
    {
      fprintf(stderr, "read ioctl failed: %d\n", rc);
      return 3;
    }

  /* hexdump first 32 bytes of data and last 32 of OOB to give a
   * quick visual without flooding the slow USB-CDC link.
   */
  printf("page=%u size=%u\n", (unsigned)page, (unsigned)size);
  printf("data[0..31]:");
  for (uint32_t i = 0; i < 32 && i < size; ++i)
    {
      printf(" %02x", buf[i]);
    }
  printf("\n");
  if (size >= SENTAI_NAND_PAGE_DATA_SIZE + 16)
    {
      printf("oob [0..31]:");
      for (uint32_t i = 0; i < 32 && (i + SENTAI_NAND_PAGE_DATA_SIZE) < size;
           ++i)
        {
          printf(" %02x",
                 buf[SENTAI_NAND_PAGE_DATA_SIZE + i]);
        }
      printf("\n");
    }
  return 0;
}

static int do_prog(int argc, char **argv)
{
  if (argc < 2)
    {
      fprintf(stderr, "usage: nandtool prog <page> <fill_byte>\n");
      return 1;
    }
  uint32_t page = (uint32_t)strtoul(argv[0], NULL, 0);
  uint8_t  fill = (uint8_t)strtoul(argv[1], NULL, 0);
  static uint8_t buf[SENTAI_NAND_PAGE_RAW_SIZE];
  memset(buf, fill, sizeof(buf));

  int fd = open_dev();
  if (fd < 0)
    {
      return 2;
    }
  struct sentai_nand_rawpage_s r =
    {
      .page = page,
      .size = SENTAI_NAND_PAGE_RAW_SIZE,
      .buf  = buf,
    };
  int rc = ioctl(fd, SENTAINANDIOC_RAWPAGE_WRITE, (unsigned long)&r);
  close(fd);
  if (rc < 0)
    {
      fprintf(stderr, "prog ioctl failed: %d\n", rc);
      return 3;
    }
  printf("page=%u fill=0x%02x: PROG ok\n", (unsigned)page, fill);
  return 0;
}

static int do_erase(int argc, char **argv)
{
  if (argc < 1)
    {
      fprintf(stderr, "usage: nandtool erase <block_abs>\n");
      return 1;
    }
  uint32_t block = (uint32_t)strtoul(argv[0], NULL, 0);
  int fd = open_dev();
  if (fd < 0)
    {
      return 2;
    }
  int rc = ioctl(fd, SENTAINANDIOC_BLOCK_ERASE_ABS,
                 (unsigned long)block);
  close(fd);
  if (rc < 0)
    {
      fprintf(stderr, "erase ioctl failed: %d\n", rc);
      return 3;
    }
  printf("block=%u: ERASE ok\n", (unsigned)block);
  return 0;
}

static int do_oob(int argc, char **argv)
{
  if (argc < 1)
    {
      fprintf(stderr, "usage: nandtool oob <page>\n");
      return 1;
    }
  uint32_t page = (uint32_t)strtoul(argv[0], NULL, 0);
  static uint8_t buf[SENTAI_NAND_PAGE_RAW_SIZE];
  memset(buf, 0xa5, sizeof(buf));

  int fd = open_dev();
  if (fd < 0)
    {
      return 2;
    }
  struct sentai_nand_rawpage_s r =
    {
      .page = page,
      .size = SENTAI_NAND_PAGE_RAW_SIZE,
      .buf  = buf,
    };
  int rc = ioctl(fd, SENTAINANDIOC_RAWPAGE_READ, (unsigned long)&r);
  close(fd);
  if (rc < 0)
    {
      fprintf(stderr, "read ioctl failed: %d\n", rc);
      return 3;
    }
  printf("page=%u OOB:", (unsigned)page);
  for (uint32_t i = 0; i < SENTAI_NAND_PAGE_SPARE_SIZE; ++i)
    {
      if ((i % 16) == 0)
        {
          printf("\n  %02x:", i);
        }
      printf(" %02x", buf[SENTAI_NAND_PAGE_DATA_SIZE + i]);
    }
  printf("\n");
  return 0;
}

static int do_bbscan(int argc, char **argv)
{
  uint32_t start = 0, count = SENTAI_NAND_TOTAL_BLOCKS;
  if (argc >= 1) start = (uint32_t)strtoul(argv[0], NULL, 0);
  if (argc >= 2) count = (uint32_t)strtoul(argv[1], NULL, 0);
  if (start + count > SENTAI_NAND_TOTAL_BLOCKS)
    {
      count = SENTAI_NAND_TOTAL_BLOCKS - start;
    }

  int fd = open_dev();
  if (fd < 0)
    {
      return 1;
    }
  unsigned bad = 0;
  printf("[bb] scanning blocks %u..%u\n",
         (unsigned)start, (unsigned)(start + count - 1));
  for (uint32_t b = start; b < start + count; ++b)
    {
      struct sentai_nand_bbcheck_s c = { .block = b };
      int rc = ioctl(fd, SENTAINANDIOC_BB_CHECK, (unsigned long)&c);
      if (rc < 0)
        {
          fprintf(stderr, "  blk=%u read fail %d\n", (unsigned)b, rc);
          continue;
        }
      if (c.is_bad)
        {
          ++bad;
          printf("  BAD blk=%u oob[0]=0x%02x\n", (unsigned)b, c.oob0);
        }
      if ((b - start) % 64 == 0 && (b - start) > 0)
        {
          printf("  ... scanned %u blocks, %u bad so far\n",
                 (unsigned)(b - start), bad);
        }
    }
  close(fd);
  printf("[bb] done: %u bad of %u scanned\n", bad, (unsigned)count);
  return 0;
}

static int do_roundtrip(int argc, char **argv)
{
  if (argc < 1)
    {
      fprintf(stderr, "usage: nandtool rt <page> "
                      "(must be page=block*64; whole block erased)\n");
      return 1;
    }
  uint32_t page = (uint32_t)strtoul(argv[0], NULL, 0);
  if ((page % SENTAI_NAND_PAGES_PER_BLOCK) != 0)
    {
      fprintf(stderr, "page must align to a block boundary "
              "(multiple of %u)\n",
              (unsigned)SENTAI_NAND_PAGES_PER_BLOCK);
      return 1;
    }
  uint32_t block = page / SENTAI_NAND_PAGES_PER_BLOCK;

  static uint8_t pattern[SENTAI_NAND_PAGE_RAW_SIZE];
  static uint8_t readback[SENTAI_NAND_PAGE_RAW_SIZE];

  for (uint32_t i = 0; i < SENTAI_NAND_PAGE_DATA_SIZE; ++i)
    {
      pattern[i] = (uint8_t)(i & 0xff);
    }
  for (uint32_t i = 0; i < SENTAI_NAND_PAGE_SPARE_SIZE; ++i)
    {
      pattern[SENTAI_NAND_PAGE_DATA_SIZE + i] = (uint8_t)(0xa0 + i);
    }
  memset(readback, 0xa5, sizeof(readback));

  int fd = open_dev();
  if (fd < 0)
    {
      return 2;
    }

  printf("[rt] erase block %u\n", (unsigned)block);
  int rc = ioctl(fd, SENTAINANDIOC_BLOCK_ERASE_ABS, (unsigned long)block);
  if (rc < 0)
    {
      fprintf(stderr, "erase failed: %d\n", rc);
      close(fd);
      return 3;
    }

  printf("[rt] write 2112 B page %u\n", (unsigned)page);
  struct sentai_nand_rawpage_s w =
    {
      .page = page,
      .size = SENTAI_NAND_PAGE_RAW_SIZE,
      .buf  = pattern,
    };
  rc = ioctl(fd, SENTAINANDIOC_RAWPAGE_WRITE, (unsigned long)&w);
  if (rc < 0)
    {
      fprintf(stderr, "prog failed: %d\n", rc);
      close(fd);
      return 4;
    }

  printf("[rt] read 2112 B back\n");
  struct sentai_nand_rawpage_s r =
    {
      .page = page,
      .size = SENTAI_NAND_PAGE_RAW_SIZE,
      .buf  = readback,
    };
  rc = ioctl(fd, SENTAINANDIOC_RAWPAGE_READ, (unsigned long)&r);
  close(fd);
  if (rc < 0)
    {
      fprintf(stderr, "read failed: %d\n", rc);
      return 5;
    }

  unsigned data_mismatches = 0;
  unsigned oob_mismatches  = 0;
  for (uint32_t i = 0; i < SENTAI_NAND_PAGE_DATA_SIZE; ++i)
    {
      if (readback[i] != pattern[i])
        {
          ++data_mismatches;
        }
    }
  for (uint32_t i = 0; i < SENTAI_NAND_PAGE_SPARE_SIZE; ++i)
    {
      if (readback[SENTAI_NAND_PAGE_DATA_SIZE + i] !=
          pattern[SENTAI_NAND_PAGE_DATA_SIZE + i])
        {
          ++oob_mismatches;
        }
    }
  printf("[rt] data_mismatches=%u  oob_mismatches=%u\n",
         data_mismatches, oob_mismatches);
  if (data_mismatches != 0 || oob_mismatches != 0)
    {
      printf("[rt] FAIL\n");
      return 6;
    }
  printf("[rt] PASS (chip-level OOB round-trip works)\n");
  return 0;
}

static void usage(void)
{
  fprintf(stderr,
          "usage:\n"
          "  nandtool id\n"
          "  nandtool read  <page> [<size>]\n"
          "  nandtool prog  <page> <fill_byte>\n"
          "  nandtool erase <block_abs>\n"
          "  nandtool oob   <page>\n"
          "  nandtool rt    <page>   (round-trip; page must be block-aligned)\n"
          "  nandtool bb    [<start_blk>] [<count>] - factory bad-block scan\n");
}

int main(int argc, FAR char *argv[])
{
  if (argc < 2)
    {
      usage();
      return 1;
    }
  const char *cmd = argv[1];
  argc -= 2;
  argv += 2;

  if (strcmp(cmd, "id") == 0)
    {
      return do_id();
    }
  if (strcmp(cmd, "read") == 0)
    {
      return do_read(argc, argv);
    }
  if (strcmp(cmd, "prog") == 0)
    {
      return do_prog(argc, argv);
    }
  if (strcmp(cmd, "erase") == 0)
    {
      return do_erase(argc, argv);
    }
  if (strcmp(cmd, "oob") == 0)
    {
      return do_oob(argc, argv);
    }
  if (strcmp(cmd, "rt") == 0)
    {
      return do_roundtrip(argc, argv);
    }
  if (strcmp(cmd, "bb") == 0)
    {
      return do_bbscan(argc, argv);
    }

  fprintf(stderr, "unknown subcommand: %s\n", cmd);
  usage();
  return 1;
}
