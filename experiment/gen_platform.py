# usage python3 gen_platform.py > file.xml

total_hosts = 512
cluster_size = 16
num_clusters = total_hosts // cluster_size

print("<?xml version='1.0'?>")
print("<!DOCTYPE platform SYSTEM \"https://simgrid.org/simgrid.dtd\">")
print("<platform version=\"4.1\">")
print("  <zone id=\"main_zone\" routing=\"Full\">")

for i in range(num_clusters):
    cluster_id = f"c{i}"
    print(f'    <cluster id="{cluster_id}" prefix="{cluster_id}_" suffix="" radical="0-15" speed="1Gf" bw="1GBps" lat="5us" bb_bw="3GBps" bb_lat="3us" />')

print("\n    ")
print('    <cluster id="M" prefix="m" suffix="" radical="0-0" speed="1Gf" bw="1GBps" lat="5us" bb_bw="3GBps" bb_lat="3us">')
print('      <prop id="role" value="master" />')
print('    </cluster>')

print(f'\n    <link id="backbone" bandwidth="5GBps" latency="2us" />')

print("\n    ")
for i in range(num_clusters):
    print(f'    <zoneRoute src="c{i}" dst="M" gw_src="c{i}_c{i}_router" gw_dst="mM_router">')
    print('      <link_ctn id="backbone" />')
    print('    </zoneRoute>')

print("  </zone>")
print("</platform>")
