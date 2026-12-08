#
# The chart library (chart.lib) in C, beside the asm (chart.gp for the
# 16-bit build).  The entries keep the numbers of chart.gp: the classes,
# then the "publish"ed C stub (here "export ... as": MsgChartBodyCreateChart
# is one C routine, CBody/cbodyCreate.goc, see CInclude/chart.goh).
# ChartLineClass' number matters to documents: a chart's line grobjs
# are saved with it (chartInt.goh).  ChartUI (the template of a chart),
# StringUI, the controllers' objects and the tool monikers come from
# UI/uiManager.ui (uic -g).  The moniker resource is an LMem block.
# SPIDER_CHART (PIZZA) is not built.
#
name chart.lib

library	geos
library	ui
library	math
library	text
library	grobj
library	spline

type	library, single

longname	"Chart Library"
tokenchars	"CHRT"
tokenid		0

nosort
resource ChartUI			object read-only shared
resource StringUI			lmem read-only shared
resource TypeControlUI			ui-object read-only shared
resource AppTCMonikerResource		lmem read-only shared
resource TypeControlToolboxUI		ui-object read-only shared
resource GroupControlUI			ui-object read-only shared
resource AxisControlUI			ui-object read-only shared
resource GridControlUI			ui-object read-only shared

export	AxisClass
export	ValueAxisClass
export	CategoryAxisClass
export	ChartBodyClass
export	ChartGroupClass
export	ChartCompClass
export	ChartObjectClass
export	ChartObjectDualClass
export	ChartObjectMultipleClass
export	LegendClass
export	PlotAreaClass
export	SeriesGroupClass
export	TitleClass
export	ColumnClass
export	BarClass
export	SeriesDualClass
export	LineSeriesClass
export	AreaClass
export	ScatterClass
export	PieClass
export	HighLowClass
export	ChartTypeControlClass
export	ChartGroupControlClass
export	ChartAxisControlClass
export	ChartGridControlClass
export	ChartRectClass
export	ChartLineClass
export	ChartSplineGuardianClass
export	LegendPairClass
export	LegendItemClass

incminor

export	MsgChartBodyCreateChart as MSGCHARTBODYCREATECHART
