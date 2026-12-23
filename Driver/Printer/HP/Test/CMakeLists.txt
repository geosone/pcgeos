# The HP "Test Printer Driver" (testprdr.geo, GeoWorks 1994): a DeskJet
# with its own driver name and one device (the test UI of the asm, the
# TestControl and TestText classes, is the print UI, which no driver of the
# port has: Port32/PLAN.md); the code is deskjet's
# (geos_dotmatrix_variant() of ../../DotMatrix/DotMatrix.cmake).
geos_dotmatrix_variant(deskjet testprdr VARIANT_GP test.gp)
