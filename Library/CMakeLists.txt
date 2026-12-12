# The libraries in C (each beside its asm).
add_subdirectory(Math)
add_subdirectory(Kernel)
add_subdirectory(Trans)
add_subdirectory(Spool)
add_subdirectory(Sound)
add_subdirectory(User)
add_subdirectory(SpecUI)
add_subdirectory(Ruler)
add_subdirectory(Styles)
add_subdirectory(Color)
add_subdirectory(Text)
add_subdirectory(Spell)
add_subdirectory(Pen)
add_subdirectory(Config)
add_subdirectory(Compress)
add_subdirectory(AnsiC)
add_subdirectory(Cell)
add_subdirectory(Parse)
add_subdirectory(SSMeta)
add_subdirectory(Spline)
add_subdirectory(Bitmap)
add_subdirectory(Impex)
add_subdirectory(GrObj)
add_subdirectory(Convert)
add_subdirectory(Chart)
add_subdirectory(Spreadsheet)
add_subdirectory(Shell)
add_subdirectory(FMTools)
add_subdirectory(Breadbox)
add_subdirectory(ParentC)
add_subdirectory(Saver)
add_subdirectory(Pref)

# The pictures (cvtpcx, cmake/GeosCvtpcx.cmake) of the libraries not in
# C yet; those in C add their own.
foreach(_art AccPnt ConView IDialC ParentC Pref
             Pref/HPrefCN Pref/Prefbg Pref/Prefint Pref/Prefintl
             Pref/Prefkbd Pref/Preflang Pref/Preflf Pref/Preflink Pref/Preflo
             Pref/Preflvl Pref/Prefmous Pref/Prefos Pref/PrefPntC Pref/Prefsnd
             Pref/Preftd Pref/Prefts Pref/Prefvid Pref/TweakUI)
  add_subdirectory(${_art}/Art)
endforeach()
