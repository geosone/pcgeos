# goc-errors.cmake -- cmake -D GOC=<goc> -D IN=<file.goc> -D OUT=<file.c>
#   [-D INC=<include dir>] -P goc-errors.cmake
# goc on a file with errors must fail, stop, and print a bounded number
# of errors (GOC_MAX_ERRORS, Tools/goc/goc.h): its parser could stay at
# the same token and print the same error for ever (ctest
# goc.errors.stop, Port32/Tests/Goc/gocerrloop.goc), or write its output
# for ever (goc.errors.dupinstance, gocdupinst.goc).
set(inc)
if(INC)
  set(inc -I${INC})
endif()
# (its output capped at 50 MB where there is a shell: a goc that loops
# must not fill the disk)
set(cap)
if(UNIX)
  set(cap sh -c "ulimit -f 100000 && exec \"$0\" \"$@\"")
endif()
execute_process(COMMAND ${cap} ${GOC} -cg ${inc} -o ${OUT} ${IN}
  RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
string(REGEX MATCHALL "Error [^\n]*" errors "${out}${err}")
list(LENGTH errors n)
message("goc: status ${rc}, ${n} errors")
if(rc EQUAL 0 OR NOT rc MATCHES "^[0-9]+$")
  message(FATAL_ERROR "goc did not fail (or did not stop): ${rc}")
endif()
if(n EQUAL 0 OR n GREATER 100)
  message(FATAL_ERROR "goc printed ${n} errors")
endif()
if(EXISTS ${OUT})
  message(FATAL_ERROR "goc left ${OUT}")
endif()
