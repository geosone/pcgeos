# The C kernel, IM/: the input manager.
# Beside the asm they replace:
#   imInit.c, imMonitors.c, imMisc.c, imPen.c, imPtr.c, imScreenSaver.c
#                   <- the input manager of imInit.asm, imMonitors.asm,
#                      imMisc.asm, imPen.asm, imPtr.asm and
#                      imScreenSaver.asm
target_sources(geos_kernel_objs PRIVATE
  imInit.c
  imMonitors.c
  imMisc.c
  imPen.c
  imPtr.c
  imScreenSaver.c
  imVariable.c)
