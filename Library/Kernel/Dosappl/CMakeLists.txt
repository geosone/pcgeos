# The C kernel, Dosappl/: running DOS programs.  Beside the asm they replace:
#   dosapplMain.c  <- DosExec of Dosappl/dosapplMain.asm (Port32: no
#                     DosExec yet; it fails)
target_sources(geos_kernel_objs PRIVATE
  dosapplMain.c)
