/****************************************************************************
 * apps/system/fxlx/fxlx_main.c
 *
 * NSH driver for the Sentai-RT1176 Eclipse FileX/LevelX user partition.
 *
 * Per the new architecture (notes/recomandari.md), board bring-up does
 * not auto-mount the FX volume.  This NSH builtin is the sole place the
 * mount happens, so a chip-level bug in FX/LX init can never wedge USB
 * enumeration or the host shell again.
 *
 * SPDX-License-Identifier: Apache-2.0
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

/* fxlx scope intentionally narrow per recomandari.md: only the
 * mount/unmount/test verbs that don't have a NSH equivalent.  File
 * operations go through the standard POSIX VFS once the volume is
 * mounted (e.g. `ls /data`, `cat /data/foo`, `echo hi > /data/bar`).
 */

extern int sentai_fx_lx_smoke(void);
extern int sentai_fx_open_blocking(void);
extern int sentai_fx_state(void);

static int do_test(void)
{
  int rc = sentai_fx_lx_smoke();
  printf("[fxlx test] rc=%d\n", rc);
  return rc;
}

static int do_mount(void)
{
  int rc = sentai_fx_open_blocking();
  printf("[fxlx mount] rc=%d\n", rc);
  return rc;
}

static int do_state(void)
{
  int s = sentai_fx_state();
  printf("[fxlx state] %d\n", s);
  return 0;
}

static void usage(void)
{
  fprintf(stderr,
          "usage:\n"
          "  fxlx test    - run LX format/open/sector_rw smoke test\n"
          "  fxlx mount   - open FX volume (format if missing); appears at /data\n"
          "  fxlx state   - report current state\n"
          "Use standard NSH for file ops once mounted:\n"
          "  ls /data ; cat /data/foo ; echo hi > /data/bar\n");
}

int main(int argc, FAR char *argv[])
{
  if (argc < 2)
    {
      usage();
      return 1;
    }
  const char *cmd = argv[1];
  if (strcmp(cmd, "test") == 0)
    {
      return do_test();
    }
  if (strcmp(cmd, "mount") == 0)
    {
      return do_mount();
    }
  if (strcmp(cmd, "state") == 0)
    {
      return do_state();
    }

  fprintf(stderr, "unknown subcommand: %s\n", cmd);
  usage();
  return 1;
}
