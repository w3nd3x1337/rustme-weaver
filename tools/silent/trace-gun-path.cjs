const fs = require('node:fs');
const path = require('node:path');

function trace(graph) {
  if (!Array.isArray(graph.classes)) throw Error('Expected a class graph');
  const classes = graph.classes;
  const byName = new Map(classes.map(c => [c.name, c]));
  const refs = c => Array.isArray(c.refs) ? c.refs : [];
  const strings = c => Array.isArray(c.strings) ? c.strings : [];
  const fields = c => Array.isArray(c.fields) ? c.fields : [];
  const incoming = name => classes.flatMap(c => {
    if (c.name === name) return [];
    const matches = refs(c).filter(r => r.owner === name ||
      String(r.descriptor).includes('L' + name + ';'));
    return matches.length ? [{ name: c.name, references: matches }] : [];
  });
  const describe = name => {
    const c = byName.get(name);
    return { name, loadedInSnapshot: !!c,
      fields: c ? fields(c).filter(f => !f.static).map(f => ({
        name: f.name, descriptor: f.descriptor, offset: f.offset
      })) : [], incoming: incoming(name) };
  };
  const movementName = 'ru/rustme/network/movement/MoveInputPacketData';
  const movement = describe(movementName);
  const controlsField = movement.fields.find(f => f.name === 'gunControls');
  const controlsName = controlsField?.descriptor.match(/^L(.+);$/)?.[1];
  const control = controlsName ? describe(controlsName) : null;
  const voice = classes.filter(c => strings(c).some(s =>
    s.includes('network/voicechat/udp/C2SVoiceChatPacket')) &&
    strings(c).includes('io/netty/channel/socket/nio/NioDatagramChannel'));
  const managers = classes.filter(c => strings(c).some(s =>
    /^net\/minecraft\/network\/NetworkManager\$/.test(s)) &&
    strings(c).includes('io/netty/channel/socket/nio/NioSocketChannel'));
  const constructors = movement.incoming.flatMap(c => c.references
    .filter(r => r.owner === movementName && r.name === '<init>')
    .map(r => ({ owner: c.name, descriptor: r.descriptor,
      methodNotResolved: true,
      sharedPool: refs(byName.get(c.name)).length > 100 })));
  return { schemaVersion: 1, sourceDump: graph.dump || null,
    evidenceScope: 'Saved class metadata; no execution or data-flow proof',
    silentAimVerified: false,
    rejectedNetworkCandidates: voice.map(c => ({ name: c.name,
      reason: 'Voice-chat UDP transport; not evidence of a weapon transport' })),
    gameNetworkCandidates: managers.map(c => ({ name: c.name,
      evidence: ['NetworkManager nested class names', 'NioSocketChannel'] })),
    movement, gunControls: control, constructorReferences: constructors,
    fireControl: describe('ru/rustme/network/gun/FireControlPacketData'),
    bulletTrace: describe('ru/rustme/network/gun/BulletTracePacketData'),
    unresolved: [
      'A constant-pool reference does not identify its owning method or execution order.',
      'movementYaw and pitch have not been shown to control weapon direction.',
      'BulletTracePacketData has not been proven to be an outgoing shot request.',
      'No supported pre-serialization callback has been established.',
      'Snapshot object offsets and class addresses are not live-process bindings.'
    ] };
}

if (require.main === module) {
  const [source, destination] = process.argv.slice(2);
  if (!source || !destination) throw Error('Usage: node trace-gun-path.cjs graph.json report.json');
  const report = trace(JSON.parse(fs.readFileSync(source, 'utf8')));
  fs.mkdirSync(path.dirname(path.resolve(destination)), { recursive: true });
  fs.writeFileSync(destination, JSON.stringify(report, null, 2) + '\n');
  console.log(JSON.stringify({ report: path.resolve(destination),
    rejectedVoiceTransports: report.rejectedNetworkCandidates.length,
    gameNetworkCandidates: report.gameNetworkCandidates.map(c => c.name),
    constructorReferences: report.constructorReferences,
    silentAimVerified: report.silentAimVerified }, null, 2));
}
module.exports = { trace };
