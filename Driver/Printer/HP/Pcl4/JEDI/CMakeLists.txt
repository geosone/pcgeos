# The PCL 4 driver for the JEDI (pcl4j.geo): the code of pcl4 and the JEDI's exit
# of a job without a reset, with its own devices.
geos_dotmatrix_variant(pcl4 pcl4j VARIANT_GP pcl4j.gp
                       PRINTCOM Job/Custom/customNoPCLReset.c)
