# The C kernel, Format/: formatting disks.  Beside the asm they replace:
#   format.c  <- DiskFormat of Format/format.asm (Port32: no DiskFormat
#                yet; no drive can be formatted)
target_sources(geos_kernel_objs PRIVATE
  format.c)
