# The epson24 driver of the Pizza (Japanese DBCS devices): the code of epson24
# with its own devices, constants and control codes (the kana table and
# the extra codes of the DBCS build).  The geode is epson24.geo of
# PIZZA/PRINTER.
geos_dotmatrix_variant(epson24 epson24p VARIANT_GP epson24.gp
                       CONSTANT epson24PConstant.def
                       SOURCES epson24PControlCodes.c
                       TREE PIZZA/PRINTER FILE epson24)
