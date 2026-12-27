# The C kernel, Dosappl/: running DOS programs.  Beside the asm they replace:
#   dosapplMain.c  <- DosExec of Dosappl/dosapplMain.asm (Port32: ghal_exec,
#                     ABI.md 13hk)
target_sources(geos_kernel_objs PRIVATE
  dosapplMain.c)
