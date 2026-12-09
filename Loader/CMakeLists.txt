# The program that starts GEOS on the host (Loader/main.c, after
# Loader/main.asm): geos, or geos.exe on dos32.
add_executable(geos main.c)
target_link_libraries(geos PRIVATE geos_kernel)

# The run tree: `cmake --install <build> --prefix <dir>` (or --component
# runtree) makes <dir> a GEOS top directory as the 16-bit filetree
# (Tools/build/product/bbxensem/bbxensem.filetree) lays one out: geos and
# geos.ini at the top, the geodes where geos_geode(... TREE) puts them,
# the fonts in USERDATA/FONT (the TrueType fonts in its TTF), the
# dictionaries in USERDATA/DICTS, the directories GEOS writes to.  Then
# "cd <dir>; ./geos" starts GEOS with GeoCalc (Port32/ABI.md section
# 13bs).
install(TARGETS geos DESTINATION . COMPONENT runtree)
install(FILES geos.ini DESTINATION . COMPONENT runtree)
install(FILES ${PROJECT_SOURCE_DIR}/FontData/Berkeley.fnt
              ${PROJECT_SOURCE_DIR}/FontData/Bison.fnt
              ${PROJECT_SOURCE_DIR}/FontData/LED.fnt
              ${PROJECT_SOURCE_DIR}/FontData/Universi.fnt
              ${PROJECT_SOURCE_DIR}/FontData/Esquire.fnt
        DESTINATION USERDATA/FONT COMPONENT runtree)
# the TrueType fonts (and their licences) the filetree names
set(_ttf)
foreach(_f nmonobi.ttf nmonobo.ttf nmonore.ttf nmonori.ttf nrombi.ttf
           nrombo.ttf nromre.ttf nromri.ttf nsansbi.ttf nsansbo.ttf
           nsansre.ttf nsansri.ttf c059bi.ttf c059bo.ttf c059re.ttf
           c059ri.ttf symbolps.ttf nimb_gpl.txt cooper.ttf OFL-SIL.txt
           franklin.ttf Franklin.txt bookmbi.ttf bookmbo.ttf bookmre.ttf
           bookmri.ttf gothicbi.ttf gothicbo.ttf gothicre.ttf gothicri.ttf
           p052bi.ttf p052bo.ttf p052re.ttf p052ri.ttf z003.ttf
           MarVoSym.ttf MarVoSym.txt markfelt.ttf)
  list(APPEND _ttf ${PROJECT_SOURCE_DIR}/FontData/Ttf/${_f})
endforeach()
install(FILES ${_ttf} DESTINATION USERDATA/FONT/TTF COMPONENT runtree)
set(_dicts ${PROJECT_SOURCE_DIR}/Tools/build/product/bbxensem/Userdata/dicts)
install(FILES ${_dicts}/EN_US.DCT ${_dicts}/EN_US.HYP ${_dicts}/EN_US.THS
              ${_dicts}/german/DE_DE.DCT ${_dicts}/german/DE_DE.HYP
              ${_dicts}/german/DE_DE.THS
        DESTINATION USERDATA/DICTS COMPONENT runtree)
# the product's token database as the local one of a new installation
# (the DOS16 file: the kernel finds it by the name in its header), with
# the icons of folders, DOS files and the product's applications
install(FILES ${PROJECT_SOURCE_DIR}/Tools/build/product/bbxensem/Images/TOKEN_DA.000
        DESTINATION PRIVDATA COMPONENT runtree)
foreach(_d DOCUMENT PRIVDATA/STATE PRIVDATA/SPOOL USERDATA/HELP
           USERDATA/TEMPLATE)
  install(DIRECTORY DESTINATION ${_d} COMPONENT runtree)
endforeach()
