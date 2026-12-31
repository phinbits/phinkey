# The app's name and version, read by both builds. To rename the app, change the two names here and
# in release/app.conf, and search for the old one: the updaters and the settings window spell it out.
# The settings folder and the names in the code stay "VKey", so that settings survive a new name.
# The bundle ID stays com.phinbits.phinkey: macOS ties the permissions to it.
app_name="PhinKey"  # shown in menus, windows and messages
app_file="PhinKey"  # PhinKey.app, PhinKey.exe, PhinKeyLite.exe

# The newest version tag is the only place that holds the version. A release is built before its tag
# exists, and passes the version in APP_VERSION. Only such a build has updates.
if [[ -n ${APP_VERSION:-} ]]; then
  version_form='^[0-9]+\.[0-9]+\.[0-9]+$'
  [[ $APP_VERSION =~ $version_form ]] || { echo "APP_VERSION is a version like 1.2.3, not $APP_VERSION" >&2; return 1; }
fi
app_version=${APP_VERSION:-$(git describe --tags --abbrev=0 --match 'v*' 2>/dev/null || echo v0.0.0)}
app_version=${app_version#v}
