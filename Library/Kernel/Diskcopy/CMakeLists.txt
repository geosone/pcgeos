# The C kernel, Diskcopy/: copying disks.  Beside the asm they replace:
#   diskcopyHigh.c  <- DiskCopy of Diskcopy/diskcopyHigh.asm with the
#                      floppy access of diskcopyIoctl.asm (Port32: floppy
#                      drives of dos32, through Format/formatIoctl.c; no
#                      other drive supports a disk copy)
target_sources(geos_kernel_objs PRIVATE
  diskcopyHigh.c)
