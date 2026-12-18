"""Generated, non-game sessions. No private logs, saves or user identifiers."""
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/"scripts"))
import joe_spectator_acceptance as a

def net(event, t, tid=3):
    return f"network={event} thread={tid} sent=1 received=1 ms={t} utc_ms=1"

def local(status, load, t):
    return f"joe_local_observation status={status} load_starts={load} observer_only=1 shared_attempt_verified=0 guest_applied=0 ms={t}"

def package(folder):
    raw=b"test-only placebo; not a game or valid mod"
    hp=hashlib.sha256(raw).hexdigest()
    token=hashlib.sha256(a.GAME+raw).hexdigest()
    build="build/synthetic"
    manifest={"schema":1,"mode":"visual-only-preview","module_version":6,"protocol":3,
              "source_commit":"1"*40,"build_directory":build,"files":[{"path":build+"/coop_observer.dll",
                    "bytes":len(raw),"sha256":hp}]}
    p=folder/"experiment.zip"
    with zipfile.ZipFile(p,"w") as z:
        z.writestr("unit/visual-preview-manifest.json",json.dumps(manifest))
        z.writestr("unit/"+build+"/coop_observer.dll",raw)
    return p,hashlib.sha256(p.read_bytes()).hexdigest(),token

def generated(token):
    h,g=9800000,10100
    sid="000000000000f234"; nonce="0000000000140001"
    # This host had another guest before. The matching guest's numbering and
    # boot clock are independent: comparing either would reject this valid run.
    host=[net("listening",h-9,2),net("worker_started",h-8),net("ready_host",h-7),
          net("disconnected",h-6),net("ready_host",h),
          f"joe_pair_link role=host session={sid} nonce={nonce} generation=2 build={token} ms={h+4}",
          local("active",4,h+10),local("done",4,h+510),
          f"joe_pair_terminal role=host request=17 host_load=4 status=done ms={h+530}",
          net("disconnected",h+600),net("stopped",h+650)]
    guest=[net("connecting",g-9,2),net("worker_started",g-8),net("ready_guest",g),
           f"joe_host_scope session_id={sid} connection_generation=1 ms={g+1}",
           f"joe_pair_link role=guest session={sid} nonce={nonce} generation=1 build={token} ms={g+5}",
           local("active",97,g+200),
           f"joe_pair_terminal role=guest request=17 host_load=4 status=done ms={g+450}",
           f"joe_host_observation status=done load_starts=4 session_id={sid} connection_generation=1 spectator_only=1 shared_attempt_verified=0 guest_applied=0 ms={g+451} valid_for_ms=619",
           local("active",97,g+700),net("host_closed",g+800),net("disconnected",g+801),net("stopped",g+850)]
    return host,guest

def parse(rows,role,token):
    return a.trace(io.BytesIO(("\n".join(rows)+"\n").encode()),role,token)

class SpectatorAcceptance(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.folder=Path(self.tmp.name)
        self.pkg,self.sha,self.token=package(self.folder)
        self.host,self.guest=generated(self.token)

    def compare(self,h=None,g=None):
        return a.accept(parse(self.host if h is None else h,"host",self.token),
                        parse(self.guest if g is None else g,"guest",self.token))

    def test_cli_different_clocks_and_generation_private(self):
        hp,gp=self.folder/"h",self.folder/"g"
        hp.write_text("\n".join(self.host)+"\n");gp.write_text("\n".join(self.guest)+"\n")
        p=subprocess.run([sys.executable,str(ROOT/"scripts/joe_spectator_acceptance.py"),
            str(hp),str(gp),str(self.pkg),"--archive-sha256",self.sha],capture_output=True,text=True,check=True)
        out=json.loads(p.stdout)
        self.assertEqual(out["guest_local_joe"],"active_around_receipt")
        self.assertFalse(out["shared_physical_attempt_verified"] or out["guest_engine_apply_verified"])
        self.assertEqual(out["native_successor"],"not_verified_by_this_check")
        for private in (self.token,self.sha,"000000000000f234","0000000000140001","10100","9800000"):
            self.assertNotIn(private,p.stdout+p.stderr)
        self.assertEqual(a.archive_token(self.pkg,self.sha),self.token)
        with self.assertRaises(ValueError):a.archive_token(self.pkg,"0"*64)

    def test_no_claim_from_similar_text_package_or_handshake(self):
        pairs=[("nonce=0000000000140001","nonce=0000000000140002"),
               ("request=17 ","request=16 "),("host_load=4 ","host_load=5 "),
               ("build="+self.token,"build="+"f"*64),
               ("connection_generation=1 ms=10101","connection_generation=2 ms=10101"),
               ("valid_for_ms=619","valid_for_ms=0"),("spectator_only=1","spectator_only=0")]
        for old,new in pairs:
            with self.subTest(old=old),self.assertRaises(ValueError):
                self.compare(g=[v.replace(old,new) for v in self.guest])
        for idx in (2,3,4,6,7,8,-1):
            with self.subTest(idx=idx),self.assertRaises(ValueError):
                self.compare(g=[v for i,v in enumerate(self.guest) if i!=idx%len(self.guest)])
        with self.assertRaises(ValueError):self.compare(h=[v for v in self.host if "status=done load_starts=" not in v])
        with self.assertRaises(ValueError):
            # The local host DONE written AFTER transmission cannot backfill it.
            h=self.host.copy();h[7],h[8]=h[8],h[7];self.compare(h=h)

    def test_guest_own_status_and_freshness(self):
        for instead in (local("done",97,10800),local("active",98,10800),local("active",97,12410),
                        local("active",97,10299),local("withdrawn",97,10800)):
            with self.subTest(instead=instead),self.assertRaises(ValueError):
                g=self.guest.copy();g[8]=instead;self.compare(g=g)
        g=self.guest.copy();g.insert(6,local("withdrawn",97,10378))
        with self.assertRaises(ValueError):self.compare(g=g)
        h=self.host.copy();h.insert(7,local("withdrawn",4,9800200))
        with self.assertRaises(ValueError):self.compare(h=h)
        g=self.guest.copy();g.insert(7,g[6])
        with self.assertRaises(ValueError):self.compare(g=g)
        g=self.guest.copy();g[7]=g[7].replace("load_starts=4","load_starts=3")
        with self.assertRaises(ValueError):self.compare(g=g)

    def test_actual_game_lifetime_breaks_even_if_withdrawal_was_missing(self):
        def life(e):return f"observer={e} value=1 thread=9 detail=0"
        for ev in ("load_started", "game_done", "shutdown", "mission_close", "game_paused", "no_game_start", "no_game_tick", "no_game_render", "gameloop_after"):
            with self.subTest(ev=ev),self.assertRaises(ValueError):
                g=self.guest.copy();g.insert(6,life(ev));self.compare(g=g)
        # A process that is already done cannot resurrect on a later connect/load.
        g=self.guest.copy();g[3:3]=[life("game_done"),life("load_started"),life("load_finished")]
        with self.assertRaises(ValueError):self.compare(g=g)
        # A complete intervening pause/unpause leaves a discontinuity.
        g=self.guest.copy();g[6:6]=[life("game_paused"),life("game_unpaused")]
        with self.assertRaises(ValueError):self.compare(g=g)
        # A missing host withdrawal must not certify a subsequently queued terminal either.
        h=self.host.copy();h.insert(8,life("game_paused"))
        with self.assertRaises(ValueError):self.compare(h=h)
        # A later ordinary shutdown does not erase an earlier completed bracket.
        g=self.guest.copy();g.insert(9,life("shutdown"));self.assertTrue(self.compare(g=g)["guest_received_host_done"])
        g=self.guest.copy();g.insert(6,life("render"));self.assertTrue(self.compare(g=g)["guest_received_host_done"])

    def test_all_receipts_use_ordered_worker_clock(self):
        g=self.guest.copy();g[7]=g[7].replace("ms=10551","ms=10549")
        with self.assertRaises(ValueError):self.compare(g=g)
        g=self.guest.copy();g[9]=net("host_closed",10501)
        with self.assertRaises(ValueError):self.compare(g=g)

    def test_paired_scope_ambiguity(self):
        h=parse(self.host,"host",self.token);g=parse(self.guest,"guest",self.token)
        with self.assertRaises(ValueError):a.accept(h+[h[-1]],g)
        with self.assertRaises(ValueError):a.accept(h,g,2)
        self.assertTrue(a.accept(h,g,1)["guest_received_host_done"])

if __name__=="__main__":unittest.main()
