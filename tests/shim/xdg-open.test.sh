#!/bin/sh
# The xdg-open shim: links pass through; sandbox-only paths (own home, /tmp) become the real ones.
# Run from the repository root: sh tests/shim/xdg-open.test.sh
set -e
S=${1:-packaging/shim/xdg-open}
RUN=${RUN:-sh} # the shell that runs the shim
t() { exp=$1; shift; got=$(env -i PATH=/usr/bin:/bin UQEXEC_SHIM_ECHO=1 "$@"); [ "$got" = "$exp" ] || { echo "FAIL: want $exp got $got ($*)"; exit 1; }; }
A=/home/me/.local/share/uqexec/apps/demo
SH="$A
/home/me/Documents"
E="HOME=/home/me UQEXEC_APP_DIR=$A UQEXEC_OWN_HOME=1"
t "https://example.org/a?b=c" $RUN $S "https://example.org/a?b=c"
t "file:///home/me/Documents/a%20b.pdf" env HOME=/home/me UQEXEC_APP_DIR=$A UQEXEC_OWN_HOME=1 UQEXEC_SHARED="$SH" $RUN $S "/home/me/Documents/a b.pdf"
t "file://$A/home/notes.txt" env HOME=/home/me UQEXEC_APP_DIR=$A UQEXEC_OWN_HOME=1 UQEXEC_SHARED="$SH" $RUN $S "/home/me/notes.txt"
t "file://$A/home/.wine/x.txt" env HOME=/home/me UQEXEC_APP_DIR=$A UQEXEC_OWN_HOME=1 UQEXEC_SHARED="$SH" $RUN $S "file:///home/me/.wine/x.txt"
t "file://$A/prefix/drive_c/r%C3%A9sum%C3%A9.doc" env HOME=/home/me UQEXEC_APP_DIR=$A UQEXEC_OWN_HOME=1 UQEXEC_SHARED="$SH" $RUN $S "file://$A/prefix/drive_c/r%C3%A9sum%C3%A9.doc"
t "file://$A/tmp/report.html" env HOME=/home/me UQEXEC_APP_DIR=$A $RUN $S "/tmp/report.html"
t "file:///home/me/notes.txt" env HOME=/home/me UQEXEC_APP_DIR=$A $RUN $S "/home/me/notes.txt"
t "file://$A/home/Documentsx/a" env HOME=/home/me UQEXEC_APP_DIR=$A UQEXEC_OWN_HOME=1 UQEXEC_SHARED="$SH" $RUN $S "/home/me/Documentsx/a"
# Windows paths go through winepath (a stand-in here, as Wine isn't in the test's PATH).
W=$(mktemp -d); printf '#!/bin/sh\n[ "$1" = -u ] && echo /home/me/.wine-file\n' > "$W/winepath"; chmod +x "$W/winepath"
t "file://$A/home/.wine-file" env PATH="$W:/usr/bin:/bin" HOME=/home/me UQEXEC_APP_DIR=$A UQEXEC_OWN_HOME=1 UQEXEC_SHARED="$SH" $RUN $S 'file://C:\users\me\x.txt'
t "file://$A/home/.wine-file" env PATH="$W:/usr/bin:/bin" HOME=/home/me UQEXEC_APP_DIR=$A UQEXEC_OWN_HOME=1 UQEXEC_SHARED="$SH" $RUN $S 'C:\users\me\x.txt'
rm -rf "$W"
echo shim ok
