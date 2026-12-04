// MVP1's two-player test: two copies of the game, one hosting and one joining through a server, play through every step a pair of players
// would, and each step is checked in what the two games wrote down. Written 2026-12-03 for the AvP port, test first: every step is written
// here before the run that can pass it, and a step that fails says why in plain words. It only reads; it starts nothing.
//
// The three kinds of run (run-net-pair.ps1 makes each, and keeps it in <host copy>\runs\net-pair-<date and time>):
//   fight:  on a deathmatch level. They join, see each other, one shoots the other, one dies and comes back, and one sends the other a chat line.
//   ride:   a co-op campaign on the trolley's level (area52, with the trolley's test copy of Area52.RIF in both copies). They join, see each
//           other, one rides the trolley (the track Bag11, which carries riders) while the other watches it move, and the level changes.
//   onfoot: a co-op campaign on foot (invasion). They join, see each other, and one sends the other a chat line. A player who dies in a
//           campaign is out until the next level, so dying and coming back are tested by fight, on a deathmatch level. Its host may have
//           no screen (-renderheadless), so that only the joiner draws on the PC. Added 2026-12-03 for the AvP port.
// All go through one server: the test server on this machine (--server local), or New York at its reserved address (--server ny).
//
// Checking a run that was made, from the folder that holds the game copies. The pair's folder is named from there, as
// <host copy>\runs\net-pair-<date and time>, e.g. mvp1-host\bin\runs\net-pair-2026-12-03-042119; a folder anywhere else is refused
// (checkedFolder below says why):
//   node <repository>\tools\hudson\test-mvp1-pair.js fight <the pair's folder> --server local [--exe-sha <the test build's sha256>]
//   node <repository>\tools\hudson\test-mvp1-pair.js ride <the pair's folder> --server ny [--exe-sha <...>]
//   node <repository>\tools\hudson\test-mvp1-pair.js onfoot <the pair's folder> --server ny [--exe-sha <...>]
// Each step prints PASS or FAIL and why. It gives back 0 only if every step passed, 1 if any failed, and 2 if it was asked wrongly.
//
// The command that would make a run, for a PowerShell prompt in the repository's folder, without starting it:
//   node test-mvp1-pair.js start fight --server local --servers-line "<the server's servers.cfg line>" --host <copy> --join <copy>
// It prints run-net-pair.ps1's command for that run, and every word the command needs that run-net-pair.ps1 doesn't have yet: those
// are the steps no run can pass until they're added. It gives back 0 if the command could run as it is, and 1 if not.
'use strict';
const fs = require('fs');
const path = require('path');
const { isRunName } = require('./run-folders.js');

// The servers a run may go through. The old New York address is never one of them: New York is reached at its reserved address only.
const kServers = {
  local: { address: '127.0.0.1', words: 'the test server on this machine' },
  ny: { address: '159.89.247.71', words: 'New York, at its reserved address' },
};
const kOldNewYorkAddress = '104.131.35.41';

// The two games, as run-net-pair.ps1 names their files, and as a person would say them
const kMachines = [{ who: 'host', words: 'the host' }, { who: 'join', words: 'the joiner' }];

// Each kind of run, its steps in order, and what run-net-pair.ps1 is given to make it. A word run-net-pair.ps1 doesn't have yet is listed
// in kWordsNeeded with what it's for, so "start" can say what's missing.
const kRuns = {
  fight: {
    level: 'jockey',
    steps: ['build', 'relay', 'join', 'see', 'shoot', 'die', 'respawn', 'chat', 'clean', 'films'],
    // A deathmatch pair's joiner already fights (hudson.cpp, the joiner's plan): all the guns 3 s after it sees the host, the shotgun
    // from 8 s to 14 s, the skeeter from 30 s to 46 s, and it leaves at 60 s. The host dies of it and comes back. The chat line goes
    // in the gap, at 20 s.
    words: ['-Frames', '6000', '-Seconds', '180', '-HostSayAt', '20'],
  },
  ride: {
    level: 'area52',
    steps: ['build', 'relay', 'join', 'see', 'ride', 'level', 'clean', 'films'],
    words: ['-Frames', '20000', '-Seconds', '300', '-Coop', '-CoopEnd', '120', '-Follow', 'Bag11'],
  },
  // Added 2026-12-03 for the AvP port: the joiner ends first, and the host plays 90 s longer so it's still there when he does
  onfoot: {
    level: 'invasion',
    steps: ['build', 'relay', 'join', 'see', 'chat', 'clean', 'films'],
    words: ['-Coop', '-Play', '-Frames', '10800', '-Seconds', '300', '-HostSpareSeconds', '90', '-HostSayAt', '20'],
  },
};
const kWordsNeeded = {
  '-RenderSwitches': 'both games draw with the split\'s new renderer (-rendernew), as run-hudson.ps1 already can for one game',
  '-HostSayAt': 'the host sends the joiner one chat line this many seconds after the smoke test',
  '-Coop': 'the pair plays the campaign the level is on',
  '-CoopEnd': 'each level\'s end is reached this many seconds after it starts, so the level changes',
  '-Follow': 'both games log where the track is once a second, so the two can be compared',
  '-Relay': 'both games go through the server -ServersLine names',
  '-ServersLine': 'the server\'s servers.cfg line',
  '-RemoteRelay': 'the one server beyond this machine the games may reach',
};

function readLines(file) {
  try {
    return fs.readFileSync(file, 'latin1').split(/\r?\n/);
  } catch (e) {
    return null;
  }
}

// Where this may read from (added 2026-12-03 for the AvP port). The pair's folder is named on the command line, and each game's run
// folder is named in that game's output, so both come from outside the tool. Each is held to what such a folder is, under the folder
// this is run from, which is the one holding the game copies (run-folders.js does the same for the other Hudson tools):
//   the pair's folder:   <copy>\bin\runs\net-pair-<date and time>, as run-net-pair.ps1 makes it in the host's copy
//   a game's run folder: <copy>\bin\runs\<date and time>, as run-hudson.ps1 makes it
// (or <copy>\runs\..., for a copy whose game is in the copy's own folder rather than in a bin folder inside it). Each part is checked,
// and the path is made again from the folder this runs in and those checked parts alone. So nothing typed or written can lead it
// anywhere else: not up and out with .., not to another drive, and not to a folder of another kind.
// A game copy's folder name, as run-folders.js has it: letters, digits, '.', '_' and '-', not starting with a '.', so never '.' or '..'
const kCopyName = /^[A-Za-z0-9][A-Za-z0-9._-]{0,99}$/;
// A pair's folder name, as run-net-pair.ps1 makes it: net-pair-yyyy-MM-dd-HHmmss
const kPairName = /^net-pair-[0-9]{4}-[0-9]{2}-[0-9]{2}-[0-9]{6}$/;

// The folder given, made again from its checked parts, or '' if it isn't <copy>\runs\<name> or <copy>\bin\runs\<name> under the
// folder this is run from. nameIsRight checks the last part.
function checkedFolder(given, nameIsRight) {
  if (typeof given !== 'string' || given === '' || given.includes('\0')) {
    return '';
  }

  const relative = path.relative(process.cwd(), path.resolve(process.cwd(), given));

  if (relative === '' || path.isAbsolute(relative)) {
    return '';
  }

  const parts = relative.split(/[\\/]+/);
  const inBin = parts.length === 4 && parts[1] === 'bin';
  const name = parts[parts.length - 1];

  if (parts.length !== (inBin ? 4 : 3) || !kCopyName.test(parts[0]) || parts[parts.length - 2] !== 'runs' || !nameIsRight(name)) {
    return '';
  }

  if (inBin) {
    return path.join(process.cwd(), path.basename(parts[0]), 'bin', 'runs', path.basename(name));
  }

  return path.join(process.cwd(), path.basename(parts[0]), 'runs', path.basename(name));
}

const pairFolderOf = (given) => checkedFolder(given, (name) => kPairName.test(name));
const runFolderOf = (given) => checkedFolder(given, isRunName);

// "key=value" lines, each key with every value it had, in order (pair.txt has a socket= line for each socket, run.txt a picture= for each picture)
function keyValues(lines) {
  const found = new Map();

  for (const line of lines || []) {
    const at = line.indexOf('=');

    if (at > 0) {
      const key = line.slice(0, at);
      if (!found.has(key)) found.set(key, []);
      found.get(key).push(line.slice(at + 1));
    }
  }

  return found;
}

function first(map, key) {
  const values = map.get(key);
  return values ? values[0] : undefined;
}

// One game of the pair: its run-hudson output in the pair's folder, and the run folder that output says it was kept in
function readMachine(pairFolder, machine) {
  const result = { ...machine, output: [], run: new Map(), log: [], resultLines: [], problem: '' };
  const output = readLines(path.join(pairFolder, `${machine.who}-output.txt`));

  if (!output) {
    result.problem = `there's no ${machine.who}-output.txt, so ${machine.words}'s game never started`;
    return result;
  }

  result.output = output;
  const kept = output.map((line) => line.match(/^run-hudson: exit code .*Kept in (.+)$/)).find(Boolean);

  if (!kept) {
    result.problem = `${machine.who}-output.txt names no folder the run was kept in, so ${machine.words}'s run kept nothing`;
    return result;
  }

  const runFolder = runFolderOf(kept[1].trim());

  if (!runFolder) {
    result.problem = `${machine.who}-output.txt says ${machine.words}'s run was kept in ${kept[1].trim()}, which isn't <copy>\\bin\\runs\\<date and time> under the folder this is run from`;
    return result;
  }

  result.run = keyValues(readLines(path.join(runFolder, 'run.txt')));
  result.resultLines = readLines(path.join(runFolder, 'hudson-result.txt')) || [];
  const log = readLines(path.join(runFolder, 'avp_log.txt'));

  if (!log) {
    result.problem = `${machine.words}'s run folder ${runFolder} has no avp_log.txt`;
    return result;
  }

  result.log = log;
  return result;
}

const pass = (why) => ({ ok: true, why });
const fail = (why) => ({ ok: false, why });

// The first machine that couldn't be read, as a failed step, or null when both were read
function unreadable(machines) {
  const broken = machines.find((m) => m.problem);
  return broken ? fail(broken.problem) : null;
}

function short(sha) {
  return sha ? sha.slice(0, 12).toLowerCase() : '(none)';
}

// A run-hudson output line's value, such as "film=" or "shutdown=", or undefined
function outputValue(machine, key) {
  const line = machine.output.find((l) => l.startsWith(`run-hudson: ${key}=`));
  return line === undefined ? undefined : line.slice(`run-hudson: ${key}=`.length);
}

// Whether a game was started with one switch, such as -rendernew, read from the command line its run.txt keeps
function ranWith(machine, name) {
  return new RegExp(`(^| )${name}( |$)`).test(first(machine.run, 'arguments') || '');
}

// A game with no screen: -renderheadless, the renderer that draws nothing. It plays the game and keeps no picture, so it has nothing to
// film. Only the host may run that way, for a pair with one drawing game on the PC; the joiner is the game that draws.
function hasNoScreen(machine) {
  return ranWith(machine, '-renderheadless');
}

// THE STEPS. Each reads the pair and its two games, and says PASS with what it saw, or FAIL with why.
const kSteps = {
  // Both games are the MVP1 test build, the same one. The joiner draws with the split's new renderer (-rendernew). The host draws the
  // same way, or has no screen at all (-renderheadless). Modified 2026-12-03 for the AvP port: a host with no screen used to fail here,
  // so a pair with one drawing game could never pass.
  build(pair, machines, options) {
    const broken = unreadable(machines);
    if (broken) return broken;
    const ways = [];

    for (const m of machines) {
      const exe = first(m.run, 'exe');
      if (exe !== 'AvPx.exe') return fail(`${m.words} ran ${exe || 'no exe run.txt names'}, and the test build is AvPx.exe`);

      if (hasNoScreen(m)) {
        if (m.who !== 'host') return fail(`${m.words} ran with -renderheadless, so it drew nothing, and the joiner is the game that draws`);
        ways.push(`${m.words} with no screen (-renderheadless)`);
        continue;
      }

      if (!ranWith(m, '-rendernew')) return fail(`${m.words} ran without -rendernew, so it drew the old way and tested nothing of the split`);
      ways.push(`${m.words} with -rendernew`);
    }

    const [hostSha, joinSha] = machines.map((m) => (first(m.run, 'sha256') || '').toLowerCase());
    if (!hostSha || hostSha !== joinSha) return fail(`the two games aren't the same build: the host ${short(hostSha)}, the joiner ${short(joinSha)}`);
    if (options.exeSha && hostSha !== options.exeSha) return fail(`the games are build ${short(hostSha)}, and the MVP1 test build is ${short(options.exeSha)}`);
    const which = options.exeSha ? 'the build --exe-sha names' : 'not held to a build: no --exe-sha was given';
    return pass(`both AvPx.exe ${short(hostSha)}, ${which}; ${ways.join(', ')}`);
  },

  // Both went through the one server this test is for, sealed, and reached nothing else
  relay(pair, machines, options) {
    const server = kServers[options.server];
    const line = first(pair, 'servers_line');
    const remote = first(pair, 'remote_relay');
    if (remote === kOldNewYorkAddress) return fail(`pair.txt has remote_relay=${kOldNewYorkAddress}, New York's old address, which MVP1 never uses`);
    if (!line) return fail('pair.txt names no server, so the games didn\'t go through one (run-net-pair.ps1\'s -Relay and -ServersLine)');

    const address = line.split(' ')[0].split(':')[0];
    if (address === kOldNewYorkAddress) return fail(`the line names New York's old address, ${kOldNewYorkAddress}, which MVP1 never uses`);
    if (address !== server.address) return fail(`the line names ${address}, and this test's server is ${server.words}, ${server.address}`);

    if (options.server === 'ny') {
      if (remote !== server.address) return fail(`pair.txt has no remote_relay=${server.address}, so the watch didn't hold the games to that one machine`);
    } else if (remote) {
      return fail(`pair.txt has remote_relay=${remote}, and the local test reaches no other machine`);
    }

    const outside = first(pair, 'off_this_machine');
    if (outside) return fail(`a game had something open beyond its server: ${outside}`);

    const broken = unreadable(machines);
    if (broken) return broken;

    const [host, join] = machines;

    if (options.server === 'ny') {
      for (const m of machines) {
        if (!m.resultLines.includes(`remote_relay_address=${server.address}`)) return fail(`${m.words}'s hudson-result.txt doesn't say it went through ${server.address}`);
      }
    }

    if (!host.log.some((l) => l.startsWith('net: this game\'s sealed channel to the relay is open'))) return fail('the host\'s sealed channel to the relay never opened');
    if (!join.log.includes('net: the joiner\'s sealed channel to the relay is open')) return fail('the joiner\'s sealed channel to the relay never opened');
    if (!host.log.includes('net: a joiner\'s handshake B is done: from here its game is sealed end to end')) return fail('the host never finished handshake B with the joiner, so their game wasn\'t sealed end to end');
    if (!join.log.includes('net: handshake B with the host is done: from here the game is sealed end to end')) return fail('the joiner never finished handshake B with the host, so their game wasn\'t sealed end to end');
    return pass(`through ${server.words}, ${line.split(' ')[0]}, sealed end to end, and nothing open beyond it`);
  },

  // The joiner got in, and each game had both players in its list
  join(pair, machines) {
    if (first(pair, 'host_ready') !== 'yes') return fail('the host never said it was ready, so nothing joined');
    const broken = unreadable(machines);
    if (broken) return broken;

    // A host that asks says it let the joiner in (networking.cpp, when it was asked); a -relayhost host lets everyone in without asking,
    // and says only that a player is joining, on its connection (modified 2026-12-03: either line is the join)
    const [host] = machines;
    const letIn = host.log.includes('net: the host let the joiner in') || host.log.some((l) => /^net: A player is joining \(connection \d+\)$/.test(l));
    if (!letIn) return fail('the host never let the joiner in, or said a player was joining');

    for (const m of machines) {
      if (!m.log.some((l) => /^net: \d+ s, I'm player \d+, 2 players in the list/.test(l))) return fail(`${m.words}'s list never had 2 players in it`);
    }

    return pass('the host let the joiner in, and both lists had 2 players');
  },

  // Each game turned to the other player and saw his body: the smoke test, which every pair run does first
  see(pair) {
    for (const { who, words } of kMachines) {
      const verdict = first(pair, `smoke_${who}`);
      if (!verdict) return fail(`pair.txt has no smoke test for ${words}`);
      if (!verdict.startsWith('passed')) return fail(`${words}'s smoke test ${verdict}`);
    }

    return pass(`the host's smoke test ${first(pair, 'smoke_host')}, the joiner's ${first(pair, 'smoke_join')}`);
  },

  // One player's shots reached the other's game and hurt him: hits from the other machine, his health going down with them (a fall or
  // his own grenade hurts him too, but never comes as a hit from the other machine)
  shoot(pair, machines) {
    const broken = unreadable(machines);
    if (broken) return broken;

    for (const m of machines) {
      const hits = m.log.map((l) => l.match(/^net: a hit from the other machine, ammunition (\d+), on behaviour (\d+), whose health was (-?\d+)$/)).filter(Boolean);
      if (hits.length === 0) continue;
      const [before, after] = [Number(hits[0][3]), Number(hits[hits.length - 1][3])];
      if (after < before) return pass(`${m.words} took ${hits.length} hits from the other machine, and the health of what they hit went from ${before} to ${after}`);
    }

    return fail('no shot from one player hurt the other: neither log has hits from the other machine ("net: a hit from the other machine") with the health going down');
  },

  // A player died, and his game said so: of the other player's shots, or because dieat= asked
  die(pair, machines) {
    const broken = unreadable(machines);
    if (broken) return broken;
    const died = machines.filter((m) => m.log.includes('net: I died'));
    if (died.length === 0) return fail('neither player died: neither log has "net: I died"');

    const how = died.map((m) => {
      const at = m.log.indexOf('net: I died');
      const hits = m.log.slice(0, at).filter((l) => l.startsWith('net: a hit from the other machine')).length;
      const asked = m.log.slice(0, at).includes('hudson: he dies now, as dieat= asks');
      return `${m.words}, ${asked ? 'as dieat= asked' : `after ${hits} hits from the other machine`}`;
    });

    return pass(`died: ${how.join('; ')}`);
  },

  // The one who died came back: he asked to, and a later line has him alive with some health
  respawn(pair, machines) {
    const broken = unreadable(machines);
    if (broken) return broken;
    const died = machines.filter((m) => m.log.includes('net: I died'));
    if (died.length === 0) return fail('nobody died, so nobody could come back');

    for (const m of died) {
      if (m.log.some((l) => l.startsWith('net: I\'m out until the next level'))) return fail(`${m.words} died in a campaign, where a player is out until the next level: coming back is tested on a deathmatch level`);
      const asked = m.log.indexOf('net: I asked to come back', m.log.indexOf('net: I died'));
      if (asked < 0) return fail(`${m.words} died and never asked to come back`);
      const alive = m.log.slice(asked + 1).find((l) => /^net: \d+ s, I'm player \d+, .*my health ([1-9]\d*), .*alive 1$/.test(l));
      if (!alive) return fail(`${m.words} asked to come back, and no later line has him alive`);
    }

    return pass(`${died.map((m) => m.words).join(' and ')} died and came back alive`);
  },

  // One player sent a chat line, and the other's game got all of it: as many letters came as went. A log holds how long it was and who
  // sent it, never its words.
  chat(pair, machines) {
    const broken = unreadable(machines);
    if (broken) return broken;
    const said = [];

    for (const m of machines) {
      const sent = m.log.map((l) => l.match(/^hudson: a chat line is sent, (\d+) letters$/)).filter(Boolean).map((x) => x[1]);
      if (sent.length === 0) continue;
      const other = machines.find((o) => o !== m);
      const came = other.log.map((l) => l.match(/^net: a chat line arrived from player (-?\d+), (\d+) letters$/)).filter(Boolean);
      if (came.length === 0) return fail(`${m.words} sent a chat line, and ${other.words}'s log never says one arrived`);
      if (!came.some((x) => x[2] === sent[0])) return fail(`${m.words} sent ${sent[0]} letters, and ${other.words}'s got ${came.map((x) => x[2]).join(', ')}`);
      said.push(`${m.words} sent ${sent[0]} letters, and ${other.words} got them from player ${came[0][1]}`);
    }

    if (said.length === 0) return fail('no chat line was sent: neither log has "hudson: a chat line is sent, N letters"');
    return pass(said.join('; '));
  },

  // One player rode the trolley: his game says the track carried him, and both games saw the track move. Every way a track can treat a
  // rider is counted, not just the one hoped for, so a push or a slip shows.
  ride(pair, machines) {
    const broken = unreadable(machines);
    if (broken) return broken;
    const kOutcomes = ['carries', 'pushes', 'crushes', 'slides from under', 'clips through', 'holds still', 'has a creature pin'];
    const counted = machines.map((m) => {
      const counts = {};
      for (const outcome of kOutcomes) counts[outcome] = m.log.filter((l) => l.startsWith(`Track carry: a track ${outcome}`)).length;
      return counts;
    });
    const riders = machines.filter((m, i) => counted[i].carries > 0);
    if (riders.length === 0) return fail('neither game says the track carried its player ("Track carry: a track carries the player")');

    const moves = [];

    for (const m of machines) {
      const places = m.log.map((l) => l.match(/^follow: \d+ s: .* at (-?\d+) (-?\d+) (-?\d+), in room /)).filter(Boolean).map((p) => p.slice(1, 4).map(Number));
      if (places.length < 2) return fail(`${m.words}'s log doesn't follow the track (follow=), so nothing says whether it moved there`);
      const [a, b] = [places[0], places[places.length - 1]];
      const moved = Math.round(Math.hypot(b[0] - a[0], b[1] - a[1], b[2] - a[2]));
      if (moved < 1000) return fail(`on ${m.words}'s machine the track moved ${moved} mm, less than a metre`);
      moves.push(`${moved} mm on ${m.words}'s`);
    }

    const tally = machines.map((m, i) => `${m.words}: ${kOutcomes.filter((o) => counted[i][o] > 0).map((o) => `${o} ${counted[i][o]}`).join(', ') || 'none'}`).join('; ');
    return pass(`the track carried ${riders.map((m) => m.words).join(' and ')}, and moved ${moves.join(' and ')} (${tally})`);
  },

  // The level changed on both games: each played at least two, and its smoke test passed on each
  level(pair, machines) {
    const broken = unreadable(machines);
    if (broken) return broken;
    const said = [];

    for (const m of machines) {
      const levels = [...new Set(m.log.map((l) => l.match(/^net: this level is (\S+): campaign/)).filter(Boolean).map((x) => x[1]))];
      if (levels.length < 2) return fail(`${m.words} played only ${levels[0] || 'no level it named'}: the next level never came (-CoopEnd)`);
      const smoke = first(pair, `smoke_${m.who}`) || '';
      const passedOn = smoke.match(/^passed on (\d+) levels/);
      if (!passedOn || Number(passedOn[1]) < 2) return fail(`${m.words}'s smoke test ${smoke || 'said nothing'}, and a changed level needs it passed on 2`);
      said.push(`${m.words}: ${levels.join(' then ')}`);
    }

    return pass(said.join('; '));
  },

  // Both ended well: exit 0, shut down cleanly, no DirectX error, and no question from Windows' firewall
  clean(pair, machines) {
    for (const { who, words } of kMachines) {
      const exit = first(pair, `${who}_exit`);
      if (exit !== '0') return fail(`${words}'s run ended with ${exit === undefined ? 'no exit code' : `exit ${exit}`}`);
      const errors = first(pair, `d3d_errors_${who}`);
      if (errors !== '0') return fail(`${words}'s log has ${errors === undefined ? 'an unknown number of' : errors} DirectX errors${first(pair, `d3d_first_${who}`) ? `, the first: ${first(pair, `d3d_first_${who}`)}` : ''}`);
    }

    if (first(pair, 'firewall_rules_before') !== first(pair, 'firewall_rules_after')) return fail('Windows\' firewall has new rules for these programs, so Windows asked and someone answered');
    const broken = unreadable(machines);
    if (broken) return broken;

    for (const m of machines) {
      const shutdown = outputValue(m, 'shutdown');
      if (shutdown !== 'clean') return fail(`${m.words} didn't shut down cleanly: shutdown=${shutdown || '(not said)'}`);
    }

    return pass('both ended with exit 0, shut down cleanly, with no DirectX error, and the firewall unchanged');
  },

  // Each game that draws filmed itself, for people to watch. A host with no screen has nothing to film, so it isn't asked for one, and
  // "film=none" is no film (both modified 2026-12-03 for the AvP port)
  films(pair, machines) {
    const broken = unreadable(machines);
    if (broken) return broken;
    const filmed = [];

    for (const m of machines) {
      if (m.who === 'host' && hasNoScreen(m)) continue;
      const film = outputValue(m, 'film');
      if (!film || film === 'none') return fail(`${m.words}'s run made no film`);
      if (!fs.existsSync(film)) return fail(`${m.words}'s film isn't where its run says: ${film}`);
      filmed.push(m.words);
    }

    return pass(filmed.length === machines.length ? 'a film of each game' : `a film of ${filmed.join(' and ')}; the host had no screen to film`);
  },
};

function options(words) {
  const said = { server: '', exeSha: '', serversLine: '', host: '', join: '' };
  const names = { '--server': 'server', '--exe-sha': 'exeSha', '--servers-line': 'serversLine', '--host': 'host', '--join': 'join' };

  for (let i = 0; i < words.length; i += 2) {
    const name = names[words[i]];
    if (!name || words[i + 1] === undefined) return { refused: `${words[i]} isn't a word this takes, or has nothing after it` };
    said[name] = words[i + 1];
  }

  if (!kServers[said.server]) return { refused: '--server is local or ny' };
  if (said.exeSha && !/^[0-9a-fA-F]{64}$/.test(said.exeSha)) return { refused: '--exe-sha is 64 hex digits' };
  said.exeSha = said.exeSha.toLowerCase();
  return said;
}

function check(kind, pairFolder, said) {
  const pair = keyValues(readLines(path.join(pairFolder, 'pair.txt')));
  const machines = kMachines.map((m) => readMachine(pairFolder, m));
  const steps = kRuns[kind].steps;
  let passed = 0;
  console.log(`MVP1 ${kind}, through ${kServers[said.server].words}: ${pairFolder}`);
  if (pair.size === 0) console.log('  (there\'s no pair.txt there, or it\'s empty: every step that reads it fails)');

  for (const step of steps) {
    const result = kSteps[step](pair, machines, said);
    if (result.ok) passed++;
    console.log(`  ${result.ok ? 'PASS' : 'FAIL'} ${step}: ${result.why}`);
  }

  console.log(`MVP1 ${kind}: ${passed} of ${steps.length} steps passed: ${passed === steps.length ? 'GREEN' : 'RED'}`);
  return passed === steps.length ? 0 : 1;
}

// The command for a run, and which of its words run-net-pair.ps1 doesn't have yet. Nothing is started.
function start(kind, said) {
  const server = kServers[said.server];
  if (!said.serversLine || !said.host || !said.join) return usage('start needs --servers-line, --host and --join');
  // A server prints its servers.cfg line with two spaces between the parts; run-net-pair.ps1 takes the line with one (added 2026-12-03)
  said.serversLine = said.serversLine.trim().split(/\s+/).join(' ');
  const address = said.serversLine.split(' ')[0].split(':')[0];
  if (address === kOldNewYorkAddress) return usage(`the line names New York's old address, ${kOldNewYorkAddress}, which MVP1 never uses`);
  if (address !== server.address) return usage(`the line names ${address}, and --server ${said.server} is ${server.address}`);

  const run = kRuns[kind];
  // Both marines' lamps on: these runs are watched on a second screen (-Lamp, added 2026-12-03)
  const words = ['-HostFolder', said.host, '-JoinFolder', said.join, '-Level', run.level, ...run.words, '-Relay', '-ServersLine', said.serversLine, '-RenderSwitches', '-rendernew', '-Lamp', 'on'];
  if (said.server === 'ny') words.push('-RemoteRelay', server.address);

  const script = readLines(path.join(__dirname, 'run-net-pair.ps1'));
  if (!script) return usage('there\'s no run-net-pair.ps1 beside this');
  const paramEnd = script.findIndex((l) => l === ')');
  const params = script.slice(0, paramEnd);
  const missing = words.filter((w) => kWordsNeeded[w] && !params.some((l) => new RegExp(`\\]\\$${w.slice(1)}\\b`).test(l)));
  // For a PowerShell prompt in the repository's folder, every value in single quotes: a value starting with a dash, like -rendernew,
  // would otherwise be read as the next parameter's name
  const quoted = words.map((w) => (/^-[A-Z]/.test(w) ? w : `'${w.replace(/'/g, "''")}'`));
  console.log(`& .\\tools\\hudson\\run-net-pair.ps1 ${quoted.join(' ')}`);

  for (const w of missing) console.log(`  can't run yet: run-net-pair.ps1 has no ${w}: ${kWordsNeeded[w]}`);
  console.log(missing.length === 0 ? 'start: this command can run as it is' : `start: ${missing.length} word(s) to add before it can run: RED`);
  return missing.length === 0 ? 0 : 1;
}

function usage(why) {
  console.log(`test-mvp1-pair: ${why}`);
  console.log('  node test-mvp1-pair.js fight|ride|onfoot <the pair\'s folder> --server local|ny [--exe-sha <sha256>]');
  console.log('    run from the folder that holds the game copies; the pair\'s folder is <copy>\\bin\\runs\\net-pair-<date and time> under it');
  console.log('  node test-mvp1-pair.js start fight|ride|onfoot --server local|ny --servers-line "<line>" --host <copy> --join <copy>');
  return 2;
}

function main(words) {
  if (words[0] === 'start') {
    if (!kRuns[words[1]]) return usage('start is followed by fight, ride or onfoot');
    const said = options(words.slice(2));
    return said.refused ? usage(said.refused) : start(words[1], said);
  }

  if (!kRuns[words[0]] || !words[1]) return usage('give it fight, ride or onfoot, and the pair\'s folder');
  const said = options(words.slice(2));
  if (said.refused) return usage(said.refused);
  const pairFolder = pairFolderOf(words[1]);
  if (!pairFolder) return usage(`${words[1]} isn't a pair's folder under the folder this is run from`);
  if (!fs.existsSync(pairFolder)) return usage(`there's no folder ${pairFolder}`);
  return check(words[0], pairFolder, said);
}

process.exitCode = main(process.argv.slice(2));
