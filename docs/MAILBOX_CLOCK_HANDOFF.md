# Coherent mailbox clock follow-up

Source review confirmed the avatar coauthor proposal. read_agreed previously
read the remote mailbox, sampled time and then acquired a second shared lock
to inspect local publication state. A worker publishing while that lock waited
could make latest/loaded timestamps newer than the earlier clock and falsely
withdraw an otherwise fresh avatar. Lock waiting also split remote/local gates
across two mailbox versions.

The agreed reader now copies remote and evaluates local freshness under one
shared lock, sampling time after acquisition/copy. The existing pure remote
validity filter applies to that same copy/time. It still zeroes every refused
output. No new authority producer, relaxed future/TTL/world gate, protocol,
format, session identity or adaptive policy change.

Deterministic regression compiles production game_bridge.c with clock/shared
lock seams in a standalone fixture. Each lock can model completion of a newer
publication before its reader copy. The original code fails that scenario;
corrected code passes O0/O2/Werror. Also checks both visual and physical reader
paths, exact TTL edge, future remote/local timestamps, epoch mismatch, local
withdrawal, remote authorization withdrawal, stop and null arguments. The
fixture's physical success is synthetic authorization, not a real game world.

Full runtime build, ordinary network suite (actual local ENet UDP, retry, scope, expiry and reconnect) and Clang static analysis passed. Probe and visual loopback checks are in progress. No game has
been run with this particular follow-up yet. This is separate from PR28's
successful actual quest load/pause/reload observation.