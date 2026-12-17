# HomeBase (hmbase.app, the PC version of GPCBase): the .goc files built as
# they are for 32 bits (BreadboxApps.cmake).
geos_bb_app(hmbase
  GOC gbas_ui.goc doc_mtds.goc dta_mtds.goc exp_mtds.goc fld_mtds.goc
      imp_mtds.goc nav_mtds.goc rpt_mtds.goc sch_mtds.goc srt_mtds.goc
      txt_strs.goc
  DEFINITIONS GPC_ONLY)
