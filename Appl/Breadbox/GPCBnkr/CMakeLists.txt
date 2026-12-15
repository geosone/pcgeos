# Banker for the GPC (gpcbnkr.app, local.mk: -DCOMPILEGPC -DGPC_ONLY).
# NOT BUILT (not in Appl/Breadbox/CMakeLists.txt), two things are missing:
#  - the library bnkrdraw (BankerDrawBitmap, Library/TDraw and its GIF art)
#    is not in the tree: the geode could not be loaded;
#  - the money arithmetic is done with operators on FloatNum (+, -, ==,
#    assignment of ints) in about 55 places of Act_mtds, Fnctns, Imp_mtds,
#    Mlt_mtds, Rcn_mtds, Rpt_mtds, Trn_mtds ...: on Port32 a FloatNum is
#    the 10-byte GEOS-80 struct, those places need the Float* routines
#    (as GPCBase's RPT_MTDS.GOC and SRT_MTDS.GOC now have them).
# Bnkr30 has the same code.  With both done, this is
#   geos_bb_app(gpcbnkr GOC <the .goc files> DEFINITIONS COMPILEGPC GPC_ONLY)
