"""Build a local, metadata-only relation between H4 events, sound nodes and media."""
import collections
from pathlib import Path
import inspect_effects as bank
children=collections.defaultdict(set)
for child,links in bank.nodes.items():
    for _,parent,_,_ in links:
        if parent:children[parent].add(child)
routes=set()
for event,actions in bank.events.items():
    pending=[node for action in actions for node in bank.plays.get(action,())]
    visited=set()
    while pending:
        node=pending.pop()
        if node in visited:continue
        visited.add(node)
        pending.extend(children.get(node,()))
        for media in bank.sources.get(node,()):
            if event and node and media:routes.add((event,node,media))
assert len({m for e,n,m in routes if e==4177713339})==6
with Path('h4_routes.inc').open('w') as out:
    for e,n,m in sorted(routes):out.write(f'{{{e}u,{n}u,{m}u}},\n')
print(len(routes),'event/node/media triples')
