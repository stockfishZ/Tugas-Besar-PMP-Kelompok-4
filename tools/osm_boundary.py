#!/usr/bin/env python3
"""Convert an explicitly selected OSM polygon to CSV and AVR header (stdlib only).
Use --list to inspect exported Overpass Turbo GeoJSON. No inferred boundary.
"""
import argparse, csv, json, math
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]

def cross(a,b,c):
    return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])

def on(a,b,c):
    return cross(a,b,c)==0 and all(min(a[i],b[i])<=c[i]<=max(a[i],b[i]) for i in (0,1))

def intersects(a,b,c,d):
    u,v,w,z = cross(a,b,c),cross(a,b,d),cross(c,d,a),cross(c,d,b)
    return (u*v<0 and w*z<0) or on(a,b,c) or on(a,b,d) or on(c,d,a) or on(c,d,b)

def validate(p):
    n=len(p)
    if not 3<=n<=24 or len(set(p))!=n: raise ValueError('Need 3–24 unique vertices')
    if sum(p[i][0]*p[(i+1)%n][1]-p[(i+1)%n][0]*p[i][1] for i in range(n))==0: raise ValueError('Zero area')
    for i in range(n):
        for j in range(i+1,n):
            if j==i+1 or (i==0 and j==n-1): continue
            if intersects(p[i],p[(i+1)%n],p[j],p[(j+1)%n]): raise ValueError('Self-intersection')

def dist(p,a,b):
    # Local metric approximation near Bandung (m per microdegree).
    x,y=(p[0]-a[0])*0.1105,(p[1]-a[1])*0.1111
    u,v=(b[0]-a[0])*0.1105,(b[1]-a[1])*0.1111
    t=max(0,min(1,(x*u+y*v)/(u*u+v*v))) if u*u+v*v else 0
    return math.hypot(x-t*u,y-t*v)

def rdp(p,tol):
    if len(p)<=2:return p
    k=max(range(1,len(p)-1),key=lambda i:dist(p[i],p[0],p[-1]))
    if dist(p[k],p[0],p[-1])<=tol:return [p[0],p[-1]]
    return rdp(p[:k+1],tol)[:-1]+rdp(p[k:],tol)

def main():
    a=argparse.ArgumentParser(); a.add_argument('geojson',type=Path); a.add_argument('--list',action='store_true'); a.add_argument('--id'); a.add_argument('--tolerance-m',type=float,default=0); args=a.parse_args()
    if not math.isfinite(args.tolerance_m) or args.tolerance_m<0: a.error('Tolerance must be finite and nonnegative')
    fs=json.loads(args.geojson.read_text())['features']
    def fid(f):return str(f.get('id',f.get('properties',{}).get('@id','')))
    polys=[f for f in fs if f.get('geometry',{}).get('type') in ('Polygon','MultiPolygon')]
    if args.list:
        for f in polys: print(fid(f),f.get('properties',{}).get('name'),f['geometry']['type'])
        return
    matches=[f for f in polys if fid(f)==args.id]
    if len(matches)!=1: a.error('Select exactly one reviewed polygon using --id (see --list)')
    f=matches[0]; g=f['geometry']; rings=g['coordinates']
    if g['type']=='MultiPolygon':
        if len(rings)!=1: a.error('Multiple areas: select/export main campus only')
        rings=rings[0]
    if len(rings)!=1: a.error('Polygon holes not supported by team contract')
    p=[]
    for lon,lat,*_ in rings[0]:
        if not (-6.895<=lat<=-6.885 and 107.606<=lon<=107.614): a.error('Coordinate outside campus search area')
        q=(round(lon*1e6),round(lat*1e6))
        if not p or p[-1]!=q:p.append(q)
    if len(p)>1 and p[0]==p[-1]:p.pop()
    original=p[:]
    if args.tolerance_m and len(p)>3:
        k=max(range(1,len(p)),key=lambda i:dist(p[i],p[0],p[0]))
        p=rdp(p[:k+1],args.tolerance_m)[:-1]+rdp(p[k:]+[p[0]],args.tolerance_m)[:-1]
    validate(p)
    deviation=max(min(dist(q,p[i],p[(i+1)%len(p)]) for i in range(len(p))) for q in original)
    with (ROOT/'config/campus_boundary.csv').open('w',newline='') as out:
        w=csv.writer(out);w.writerow(['vertex_id','lat_e6','lon_e6']);w.writerows((i+1,y,x) for i,(x,y) in enumerate(p))
    header=ROOT/'arduino/src/geofence/campus_boundary.h'
    header.write_text('#ifndef CAMPUS_BOUNDARY_H\n#define CAMPUS_BOUNDARY_H\n#include "../common/types.h"\n#ifdef __AVR__\n#include <avr/pgmspace.h>\n#define CAMPUS_FLASH PROGMEM\n#else\n#define CAMPUS_FLASH\n#endif\n/* Data © OpenStreetMap contributors; ODbL 1.0. */\n#define CAMPUS_VERTEX_COUNT %dU\nstatic const GeoPoint campus_vertices[CAMPUS_VERTEX_COUNT] CAMPUS_FLASH = {\n'%len(p)+''.join('    {%dL, %dL},\n'%(y,x) for x,y in p)+'};\n#endif\n')
    (ROOT/'config/boundary_source.json').write_text(json.dumps({'source':'OpenStreetMap contributors','license':'ODbL 1.0','osm_id':args.id,'properties':f.get('properties',{}),'original_vertices':len(original),'vertices':len(p),'tolerance_m':args.tolerance_m,'max_original_vertex_to_simplified_edge_m':deviation},indent=2)+'\n')
    print(f'{len(original)} -> {len(p)} vertices; sampled boundary deviation {deviation:.2f} m. Review against main-campus fence before use.')
if __name__=='__main__':main()
