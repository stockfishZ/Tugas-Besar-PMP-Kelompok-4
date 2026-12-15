#!/usr/bin/env python3
"""Download candidate OSM way, preserving its node order and source metadata."""
import json
from pathlib import Path
from urllib.request import Request, urlopen
ROOT=Path(__file__).resolve().parents[1]
WAY=177629384
url=f'https://api.openstreetmap.org/api/0.6/way/{WAY}/full.json'
with urlopen(Request(url,headers={'User-Agent':'ITB-campus-tracker-student-project/1.0'}),timeout=30) as r:
    data=json.load(r)
nodes={e['id']:e for e in data['elements'] if e['type']=='node'}
w=next(e for e in data['elements'] if e['type']=='way' and e['id']==WAY)
if w['nodes'][0]!=w['nodes'][-1]:raise SystemExit('OSM way is not a closed polygon; review in Overpass Turbo.')
coords=[[nodes[n]['lon'],nodes[n]['lat']] for n in w['nodes']]
props=dict(w.get('tags',{}),osm_version=w.get('version'),osm_timestamp=w.get('timestamp'))
f={'type':'Feature','id':f'way/{WAY}','properties':props,'geometry':{'type':'Polygon','coordinates':[coords]}}
p=ROOT/'config/osm_ganesha.geojson';p.write_text(json.dumps({'type':'FeatureCollection','features':[f]},indent=2)+'\n')
print(p, len(coords)-1,'vertices; inspect polygon on OSM before conversion.')
