# The DeskJet driver for the JEDI (deskjetj.geo): the code of deskjet and the
# JEDI's exit of a job without a reset, with its own devices.
geos_dotmatrix_variant(deskjet deskjetj VARIANT_GP deskjetj.gp
                       PRINTCOM Job/Custom/customNoPCLReset.c)
