# The C kernel, Format/: formatting disks.  Beside the asm they replace:
#   format.c       <- DiskFormat of Format/format.asm, with the flow of
#                     formatInit, formatFormat and formatVerify (Port32:
#                     floppy drives of dos32; no other drive can be
#                     formatted)
#   formatIoctl.c  <- formatIoctl.asm and formatLow.asm: DOS IOCTL access
#                     to a floppy (dos32), shared with DiskCopy
target_sources(geos_kernel_objs PRIVATE
  format.c
  formatIoctl.c)
