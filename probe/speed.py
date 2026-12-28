# speed.py <Conqueror.log>: the median GPU time of the frames of zz_mtl_speed (the last 250 before the switch to TAA alone, the last 200 of all)
import re,sys,statistics as st
t=[float(m.group(1)) for m in re.finditer(r"GPU frame \d+: ([\d.]+) ms",open(sys.argv[1],errors="replace").read())]
print(len(t),"frames; TAA + NIS %.3f ms, TAA %.3f ms"%(st.median(t[-560:-320]),st.median(t[-230:-20])) if len(t)>700 else t[:5])
