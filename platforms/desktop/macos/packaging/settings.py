import os
base=os.environ['CPYMO_PREVIEW_WORK']
release=os.environ['CPYMO_RELEASE_DIR']
files=[os.path.join(release,'CPyMO.app'),os.path.join(base,'.release-notes')]
symlinks={'Applications':'/Applications'}
background=os.path.join(base,'background.tiff')
icon_locations={'CPyMO.app':(191,198),'Applications':(449,198)}
window_rect=((170,146),(640,418))
icon_size=78
text_size=13
default_view='icon-view'
show_status_bar=False
show_tab_view=False
show_toolbar=False
show_pathbar=False
show_sidebar=False
format='UDZO'
filesystem='HFS+'


icon=os.path.join(base,"CPyMO-Installer-Final.icns")
