# The epson48 driver of the Pizza (Japanese DBCS devices): the code of epson48
# with its own devices, constants and control codes (the kana table and
# the extra codes of the DBCS build).  The geode is epson48.geo of
# PIZZA/PRINTER.
geos_dotmatrix_variant(epson48 epson48p VARIANT_GP epson48.gp
                       CONSTANT epson48PConstant.def
                       SOURCES epson48PControlCodes.c
                       TREE PIZZA/PRINTER FILE epson48)
