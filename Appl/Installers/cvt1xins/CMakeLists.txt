# Convert 1.x Installer (cvt1xins.app, the installer of a Breadbox product): plain goc of the 16-bit
# build, the .gp as it is, the goc files through goc -cg; the product itself
# is the resource data of the RES*.GOC files.
geos_installer(cvt1xins GP cvt1xins.gp
               GOC INSTALL.GOC RESA.GOC RESB.GOC RESC.GOC )
