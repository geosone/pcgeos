# The C kernel, Diskcopy/: copying disks.  Beside the asm they replace:
#   diskcopyHigh.c  <- DiskCopy of Diskcopy/diskcopyHigh.asm (Port32: no
#                      DiskCopy yet; no drive supports it)
target_sources(geos_kernel_objs PRIVATE
  diskcopyHigh.c)
