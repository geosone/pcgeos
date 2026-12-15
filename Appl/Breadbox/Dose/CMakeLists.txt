# Insulin Calc (dose.app).  NOT BUILT (not in Appl/Breadbox/CMakeLists.txt):
# it imports the library gadgets (TimeInputClass, DateInput ... of
# objects/gadgets.goh), whose 14,600 lines of asm and .ui files
# (Library/Gadgets) are not ported yet.  When gadgets is, this is
#   geos_bb_app(dose GOC ui.goc carbs.goc Export.goc favs.goc functs.goc
#               graph.goc process.goc strings.goc)
# (with <objects/...> found: BreadboxApps.cmake links lc/objects to
# CInclude/Objects).
