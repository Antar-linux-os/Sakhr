#!/bin/bash
# Final measurement pass: numbers with PSS, plus the screenshot set.
set -u
D=/tmp/sakhr-panel
export DISPLAY=:99
export LD_LIBRARY_PATH=$D/libs/usr/lib/x86_64-linux-gnu
pkill -f firefox-esr 2>/dev/null; pkill -f sakhr_panel.py 2>/dev/null; sleep 0.6
rm -f $D/cold.txt $D/metrics.json

# 1) cold start x5 : process start -> panel first paint
for i in 1 2 3 4 5; do
  rm -f $D/metrics.json
  setsid nohup python3 $D/sakhr_panel.py > $D/panel.log 2>&1 &
  for k in $(seq 1 300); do [ -f $D/metrics.json ] && break; sleep 0.02; done
  sleep 0.2
  python3 -c "import json;print(json.load(open('$D/metrics.json'))['ms_to_first_paint'])" >> $D/cold.txt
  pkill -f sakhr_panel.py; sleep 0.6
done

# 2) steady panel
rm -f $D/metrics.json
setsid nohup python3 $D/sakhr_panel.py > $D/panel.log 2>&1 &
sleep 30
python3 $D/ctl.py dump > /dev/null
cp $D/metrics.json $D/metrics_idle.json

# 3) desktop shot
xdotool mousemove 983 291 click 1; sleep 0.4
xdotool mousemove 500 400; sleep 0.3
scrot -o $D/shot-01-desktop.png

# 4) menu latency, 12 real clicks
for i in $(seq 1 12); do
  xdotool mousemove 993 746 click 1; sleep 0.7
  xdotool mousemove 400 400 click 1; sleep 0.5
done
python3 $D/ctl.py dump > /dev/null
cp $D/metrics.json $D/metrics_menu.json

# 5) menu shots
xdotool mousemove 993 746 click 1; sleep 0.8
scrot -o $D/shot-02-menu.png
xdotool key Escape; sleep 0.4
xdotool mousemove 400 400 click 1; sleep 0.6
python3 $D/ctl.py "search:ال" > /dev/null; sleep 1.0
scrot -o $D/shot-02b-menu-search.png
xdotool mousemove 400 400 click 1; sleep 0.6

# 6) quick settings
xdotool mousemove 60 746 click 1; sleep 0.8
scrot -o $D/shot-03-quick.png
xdotool mousemove 400 400 click 1; sleep 0.5

# 7) browser session
rm -rf /tmp/ffhome; mkdir -p /tmp/ffhome
HOME=/tmp/ffhome setsid nohup firefox-esr --no-remote $D/page.html > $D/ff.log 2>&1 &
sleep 40
xdotool key Escape; sleep 1
scrot -o $D/shot-04-session-browser.png
python3 - <<'PY'
import glob, json
def pss(pid):
    try:
        for ln in open(f"/proc/{pid}/smaps_rollup"):
            if ln.startswith("Pss:"): return int(ln.split()[1])
    except OSError: return 0
    return 0
def rss(pid):
    try:
        for ln in open(f"/proc/{pid}/status"):
            if ln.startswith("VmRSS:"): return int(ln.split()[1])
    except OSError: return 0
    return 0
FF = {"firefox-esr","Web Content","Privileged Cont","WebExtensions","file:// Content",
      "RDD Process","Socket Process","Utility Process","Isolated Web Co","Web Content (Preallocated)"}
tot_p, tot_r, fam_p, fam_r = {}, {}, 0, 0
for d in glob.glob("/proc/[0-9]*"):
    pid = int(d.split("/")[-1])
    try: comm = open(f"{d}/comm").read().strip()
    except OSError: continue
    p, r = pss(pid), rss(pid)
    if p <= 2000: continue
    tot_p[comm] = tot_p.get(comm, 0) + p
    tot_r[comm] = tot_r.get(comm, 0) + r
    if comm in FF: fam_p += p; fam_r += r
res = {
 "panel_pss_mb": round(tot_p.get("python3",0)/1024,1),
 "panel_rss_mb": round(tot_r.get("python3",0)/1024,1),
 "xserver_pss_mb": round(tot_p.get("Xvfb",0)/1024,1),
 "browser_family_pss_mb": round(fam_p/1024,1),
 "browser_family_rss_mb": round(fam_r/1024,1),
 "session_total_pss_mb": round((tot_p.get("python3",0)+tot_p.get("Xvfb",0)+fam_p)/1024,1),
 "breakdown_pss": {k: round(v/1024,1) for k,v in sorted(tot_p.items(), key=lambda kv:-kv[1])[:10]},
}
open("/tmp/sakhr-panel/metrics_browser.json","w").write(json.dumps(res, indent=1))
print(json.dumps(res, indent=1))
PY
pkill -f firefox-esr; sleep 1
python3 $D/ctl.py quit > /dev/null 2>&1; sleep 0.5
pkill -f sakhr_panel.py 2>/dev/null
echo "== cold =="; cat $D/cold.txt
