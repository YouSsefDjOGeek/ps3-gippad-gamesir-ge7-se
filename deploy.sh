# SPDX-License-Identifier: GPL-2.0-only
#!/usr/bin/env bash
# Upload build/gippad.sprx to the PS3 and load it through webMAN.
#   ./deploy.sh [ps3-ip] [slot]      default 192.168.1.4, slot 3
# A plugin cannot be reloaded into a slot without a reboot (HEN keeps the old entry):
# reboot first with  curl http://<ps3>/restart.ps3  and wait ~70 s.
set -euo pipefail
cd "$(dirname "$0")"
PS3="${1:-192.168.1.4}"; SLOT="${2:-3}"
curl -s -m 60 -T build/gippad.sprx "ftp://$PS3/dev_hdd0/plugins/gippad.sprx"
curl -s -m 20 -o /dev/null -w "load: http %{http_code}\n" "http://$PS3/loadprx.ps3?prx=/dev_hdd0/plugins/gippad.sprx&slot=$SLOT"
sleep 3
curl -s -m 10 "http://$PS3/vshplugin.ps3mapi" | PYTHONIOENCODING=utf-8 python -I -c "import sys,re,html; t=re.sub(r'\s+',' ',html.unescape(re.sub(r'<[^>]+>',' ',sys.stdin.read()))); m=re.search(r'Slot Name File name(.{0,230})',t); print(('slots:'+m.group(1)).encode('ascii','replace').decode() if m else 'no slot table')"
