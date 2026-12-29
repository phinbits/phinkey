#!/bin/zsh
# Types into real apps with the keyboard running and checks the text that arrives.
#
#   macos/trial.sh [runs] [app...]      apps: chrome terminal code (default: all)
#
# TAKES OVER THE KEYBOARD AND THE SCREEN, so run it only when the person at this Mac agrees, and
# only with the apps a change can affect. Chrome and VS Code run with throwaway profiles, so your
# own windows, history and settings are not touched. EVKey and the installed copy are closed
# during the trial and opened again after it.
set -euo pipefail
cd "${0:a:h}/.."
source ./app.sh
runs=${1:-5}
apps=(${@:2}); (( $#apps )) || apps=(chrome terminal code)
work=$(mktemp -d)
app=$PWD/build/$app_file.app/Contents/MacOS/$app_file
installed_app=/Applications/$app_file.app
typist=$PWD/macos/.build/release/vkey-trial
evkey=$(pgrep -x EVKey || true)
installed=$(pgrep -f "^$installed_app/" || true)
failed=()

cleanup() {
  pkill -f $work || true
  pkill -f "^$app" || true
  [[ -z $evkey ]] || open -a EVKey
  [[ -z $installed ]] || open $installed_app
  rm -rf $work
}
trap cleanup EXIT
trap 'exit 130' INT TERM

macos/build.sh >/dev/null
[[ -z $evkey$installed ]] || { kill ${=evkey} ${=installed}; sleep 1 }
settings="$work/home/Library/Application Support/VKey"
mkdir -p $settings
print '{"method": "vni", "restore_misspelt": false, "restore_english": false, "undo_hotkey": "cmd", "auto_switch": true}' \
  >$settings/settings.json
CFFIXED_USER_HOME=$work/home $app >$work/vkey.log 2>&1 &
sleep 2
pkill -f "^$app --settings" || true

# Every name leads to this page, so visiting d*.test fills the history the suggestions come from.
python3 -I -c '
import http.server, sys
class Page(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200); self.send_header("Content-Type", "text/html"); self.end_headers()
        self.wfile.write(b"<title>dantri</title>")
    def log_message(self, *args): pass
class Server(http.server.HTTPServer):
    # Browsers also try https here, which this server can only refuse.
    def handle_error(self, *args): pass
server = Server(("127.0.0.1", 0), Page)
print(server.server_port, flush=True)
server.serve_forever()
' $work >$work/port &
until [[ -s $work/port ]]; do sleep 0.1; done
port=$(<$work/port)

try() {  # name, pid, field, [file]
  print "== $1"
  osascript -e "tell application \"System Events\" to set frontmost of (first process whose unix id is $2) to true"
  sleep 1
  $typist $2 $3 $runs 40 ${4:-} || failed+=($1)
}

chrome() {
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --user-data-dir=$work/chrome --no-first-run --no-default-browser-check --use-mock-keychain \
    --host-resolver-rules="MAP * 127.0.0.1:$port" http://dantri.test/ http://dulich.test/ >/dev/null 2>&1 &
  local pid=$!
  sleep 8
  try chrome $pid address
  kill $pid
}

for name in $apps; do
  case $name in
    chrome) chrome ;;
    code)
      : >$work/note.txt
      "/Applications/Visual Studio Code.app/Contents/MacOS/Code" --user-data-dir=$work/code \
        --extensions-dir=$work/extensions --disable-workspace-trust --skip-welcome $work/note.txt >/dev/null 2>&1 &
      pid=$!
      sleep 8
      try code $pid focused
      kill $pid
      ;;
    terminal)
      print "#!/bin/sh\nexec cat >$work/lines" >$work/lines.command
      chmod +x $work/lines.command
      open -n -a Terminal $work/lines.command
      until [[ -e $work/lines ]]; do sleep 0.1; done
      pid=$(pgrep -nx Terminal)
      try terminal $pid file $work/lines
      kill $pid
      ;;
    *) print -u2 "unknown app $name"; exit 2 ;;
  esac
done

(( $#failed == 0 )) && print "all right" || { print "wrong text in: $failed"; exit 1 }
