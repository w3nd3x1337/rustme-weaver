"""Semantic signatures contain type/field identities, never process addresses."""
import json
from pathlib import Path


def definitions():
    return json.loads((Path(__file__).with_name('reference')/'semantic-signatures.json').read_text(encoding='utf-8'))['signatures']


def schema_match(graph,spec):
    anchor=spec['anchor']
    if anchor not in graph.classes:return dict(status='unavailable',anchor=anchor,reason='anchor class is not loaded')
    fields=list(graph.fields(anchor));offsets={}
    for name,typ in spec.get('fields',{}).items():
        matches=[f for f in fields if f['name']==name and f['type']==typ and not f['access']&8]
        if len(matches)!=1:return dict(status='unavailable',anchor=anchor,reason='field signature mismatch: '+name)
        offsets[name]=matches[0]['offset']
    return dict(status='matched',anchor=anchor,fields=offsets,proof='stable semantic type and exact instance-field descriptors')


def resolve(graph,key,with_owners=True):
    cache=getattr(graph,'semantic_signature_cache',None)
    if not isinstance(cache,dict):cache={};graph.semantic_signature_cache=cache
    cache_key=(key,with_owners)
    if cache_key in cache:return cache[cache_key]
    spec=definitions()[key];result=schema_match(graph,spec)
    if result['status']!='matched':
        for alternative in spec.get('alternatives',[]):
            candidate=schema_match(graph,alternative)
            if candidate['status']=='matched':
                spec=dict(spec,**alternative);result=candidate;break
    if result['status']=='matched' and with_owners and spec.get('owners'):
        from semantic_refs import owners
        rows=owners(graph,spec['anchor'],key!='hit-feedback')
        if spec.get('ownerAnchor'):
            rows+=owners(graph,spec['ownerAnchor'],key!='hit-feedback',symbol_source=spec['anchor'])
        result['owners']=sorted({row['name'] for row in rows})
        result['proof']+='; owner classes reference its interned constant-pool symbols'
    cache[cache_key]=result
    return result
