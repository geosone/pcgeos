/*
 * processLabel.c -- after processLabel.asm, the printing of label
 * sheets (PrintGraphicsLabels and its helpers).  It is assembled only
 * with LABELS defined (_LABELS of spoolConstant.def), which local.mk
 * has commented out for every product, as are the label parts of the
 * PageSizeControl and PrintControl UI it goes with: the default spooler
 * prints a label sheet as an ordinary page, and so does Port32.  Nothing
 * is in use; the code would come with the label UI.
 */
#include "spoolLocal.h"
