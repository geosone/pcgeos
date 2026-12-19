# Graphics Viewer (graphvwr.app, the Breadbox picture viewer: BMP, PCX, GIF,
# PNG, JPEG, SVG and WebP through the libraries giflib, pnglib, ijgjpeg,
# svglib and webplib, thumbnails on thumbdb): its .goc files as they are
# (BreadboxApps.cmake).  Port32/ABI.md 13ec.
geos_bb_app(graphvwr
  GOC MAIN/bmpview.goc IMPBMP/imp_bmp.goc IMPBMP/impbmp.goc IMPBMP/impgif.goc
      IMPBMP/imppcx.goc
  C GRAPH/quant.c
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Art)
