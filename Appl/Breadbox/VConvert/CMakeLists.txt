# V-Convert (vconvert.app, Breadbox): the vector converter (CGM and HPGL to
# a graphics string or GrObj objects, over the meta drawing layer meta.lib
# and GrObj), the .goc files built as they are for 32 bits
# (BreadboxApps.cmake); the asm (asmtools/asmtoolsManager.asm: the
# parameter wrappers of the GrObjBody's transfer format messages) is
# asmtools/asmtoolsManager.goc.  Port32/ABI.md 13ek.
geos_bb_app(vconvert FOLLOW_IFDEF
  GOC vconv/vconv.goc export/export.goc export/expobj.goc grobj/grobj.goc
      asmtools/asmtoolsManager.goc)
