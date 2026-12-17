# GeoZip (geozip.app), the zip file manager of Breadbox on the libraries
# minizip, dirlist (the directory lister) and extui: its .goc files as they
# are (Appl/Breadbox/BreadboxApps.cmake).
geos_bb_app(geozip
  GOC apptools.goc compress.goc dialogs.goc extract.goc newdoc.goc process.goc
      Strings.goc view.goc zipui.goc)
