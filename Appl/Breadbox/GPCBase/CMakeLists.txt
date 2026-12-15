# HomeBase for the GPC (gpcbase.app, local.mk: GOCFLAGS -DGPC_ONLY): the
# .goc files built as they are for 32 bits (BreadboxApps.cmake).
geos_bb_app(gpcbase
  GOC gbas_ui.goc DOC_MTDS.GOC DTA_MTDS.GOC Exp_mtds.goc FLD_MTDS.GOC
      Imp_mtds.goc NAV_MTDS.GOC RPT_MTDS.GOC SRT_MTDS.GOC Sch_mtds.goc
      TXT_STRS.GOC
  DEFINITIONS GPC_ONLY)
