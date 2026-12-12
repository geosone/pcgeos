#
# The IJG JPEG library (ijgjpeg.lib) in C on Port32; the 16-bit build
# keeps ijgjpeg.gp.  The entries are in the order of ijgjpeg.gp.  The
# asm error jump of ijgjpeg.gp (ASMTOOLS/asmtoolsManager.asm) is C in
# SUPPT/JERROR.c (Port32/ABI.md section 13ci).
#
name ijgjpeg.lib
longname "IJG JPEG Library"
tokenchars "IJPG"
tokenid 16424

type library, single, c-api

entry IJGJPEGENTRY

library geos
library ui
library ansic

export jpeg_std_error
export jpeg_CreateCompress
export jpeg_CreateDecompress
export jpeg_destroy_compress
export jpeg_destroy_decompress
export jpeg_stdio_dest
export jpeg_stdio_src
export jpeg_set_defaults
export jpeg_set_colorspace
export jpeg_default_colorspace
export jpeg_set_quality
export jpeg_set_linear_quality
export jpeg_add_quant_table
export jpeg_quality_scaling
export jpeg_simple_progression
export jpeg_suppress_tables
export jpeg_alloc_quant_table
export jpeg_alloc_huff_table
export jpeg_start_compress
export jpeg_write_scanlines
export jpeg_finish_compress
export jpeg_write_raw_data
export jpeg_write_marker
export jpeg_write_tables
export jpeg_read_header
export jpeg_start_decompress
export jpeg_read_scanlines
export jpeg_finish_decompress
export jpeg_read_raw_data
export jpeg_has_multiple_scans
export jpeg_start_output
export jpeg_finish_output
export jpeg_input_complete
export jpeg_new_colormap
export jpeg_consume_input
export jpeg_calc_output_dimensions
export jpeg_set_marker_processor
export jpeg_read_coefficients
export jpeg_write_coefficients
export jpeg_copy_critical_parameters
export jpeg_abort_compress
export jpeg_abort_decompress
export jpeg_abort
export jpeg_destroy
export jpeg_resync_to_restart
export jpeg_init_loadProgress
export jpeg_set_error_handler_context
