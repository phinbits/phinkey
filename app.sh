# The app's name and version, read by both builds. To rename the app, change the two names here and
# build again. The bundle ID, the settings folder and the names in the code stay "VKey", so that
# settings and permissions survive a new name.
app_name="VNKey"  # shown in menus, windows and messages
app_file="VNKey"  # VNKey.app, VNKey.exe

# The newest version tag is the only place that holds the version.
app_version=$(git describe --tags --abbrev=0 --match 'v*' 2>/dev/null || echo v0.0.0)
app_version=${app_version#v}
