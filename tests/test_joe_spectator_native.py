"""Entirely generated, not a game run. No private inputs or game files."""
import io
import ctypes
import re
import shutil
import json
from pathlib import Path
import sys
import subprocess
import tempfile
import unittest

from test_joe_spectator_acceptance import ROOT, generated, local, net, package
sys.path.insert(0, str(ROOT/"scripts"))
import joe_spectator_acceptance as pair
from joe_spectator_native import NativeRows
from joe_replay_frames import name_words


def group(n, hit, base, load):
    t = base + 500*n
    garage = n >= hit+2
    ids = [251010001, 251010037, 251010002, 251010003, 251010032, 251010003] + ([251010034] if garage else [])
    rows = [f"quest_observation sample={n} ms={t} event=3 thread=851 status=5 key=2 kind=12 state=0 children={len(ids)} identity_verified=0"]
    def obj(k, i):
        q = ids[i]
        state = (1 if i < 5 else int(n >= hit) if i == 5 else 0)
        first, second = name_words(q)
        return f"{k} sample={n} " + ("matched=1 " if k=="quest_named" else "") + f"slot={i} text_id={q} state={state} name0={first} name1={second}"
    rows += [obj("quest_child", i) for i in range(len(ids))]
    k = 3 if n == hit else 1 if n in (1, hit+2) else 2
    rows += [obj("quest_named",5),
             f"quest_transition sample={n} kind={k} before_ms={t-500 if k==3 else 0} after_ms={t if k==3 else 0} slot={5 if k==3 else 0} from_state=0 to_state={int(k==3)}",
             f"quest_sample_end sample={n} budget_end=0",
             f"script_progress ms={t} event=3 epoch=8 load_starts={load} load_phase=2 initialized=1 loaded=1 paused=0 status=5 world_verified=0 checkpoint_verified=0 mission_number=2 mission_part=1"]
    if 2 <= n <= hit+1:
        rows += [local("done" if n >= hit else "active", load, t)]
    if n == hit+2: rows += [local("withdrawn", load, t)]
    lock = int(hit <= n < hit+2)
    xyz = "0.00000,0.00000,0.00000"
    rows += [f"player_control status=3 mode={lock*10} native_lock_query={lock} ownership_verified=0",
             f"player_sample ms={t+1} epoch=8 guid=29 xyz={xyz} model_valid=1 model={xyz} heading_valid=1 heading=0.000000"]
    return rows


def logs(token, guest_hit=4):
    h,g=9800000,10100
    hr,gr=generated(token)
    # Host and guest clocks differ; guest advances locally only AFTER bracketing the
    # real-format receipt while ACTIVE. No inference about who pressed a button.
    hh=hr[:6]; gg=gr[:5]
    for n in range(1,7):
        hh.extend(group(n,3,h,4))
        if n==3:hh.append(hr[8].replace("ms=9800530",f"ms={h+1520}"))
    hh.extend([net("disconnected",h+3500),net("stopped",h+3501)])
    for n in range(1,guest_hit+4):
        gg.extend(group(n,guest_hit,g,97))
        if n==2:
            gg.extend([gr[6].replace("ms=10550",f"ms={g+1250}"),
                       gr[7].replace("ms=10551",f"ms={g+1251}")])
    gg.extend([net("host_closed",g+500*(guest_hit+3)+100),net("stopped",g+500*(guest_hit+3)+101)])
    return hh,gg


class NativeSuccessor(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.d=Path(self.temp.name);self.pkg,self.sha,self.token=package(self.d)
        self.h,self.g=logs(self.token)

    def verdict(self,h=None,g=None):
        n = (NativeRows(),NativeRows())
        es = [pair.trace(io.BytesIO(("\n".join(rows)+"\n").encode()),role,self.token,scan)
              for rows,role,scan in ((self.h if h is None else h,"host",n[0]),
                                     (self.g if g is None else g,"guest",n[1]))]
        result=pair.accept(*es,native=n)
        self.assertFalse(result["guest_engine_apply_verified"] or result["shared_physical_attempt_verified"])
        self.assertTrue(result["guest_received_host_done"])
        return result["native_successor"]

    def test_separate_native_successors_without_causality(self):
        both={"host":"garage_active_observed","guest":"garage_active_observed"}
        self.assertEqual(self.verdict(),both)
        hostfile,guestfile=self.d/"host",self.d/"guest"
        hostfile.write_text("\n".join(self.h)+"\n");guestfile.write_text("\n".join(self.g)+"\n")
        r=subprocess.run([sys.executable,str(ROOT/"scripts/joe_spectator_acceptance.py"),
            str(hostfile),str(guestfile),str(self.pkg),"--archive-sha256",self.sha,"--native-successor"],
            capture_output=True,text=True,check=True)
        self.assertEqual(json.loads(r.stdout)["native_successor"],both)
        for secret in (self.sha,self.token,"251010034","851","9801520","0000000000140001"):
            self.assertNotIn(secret,r.stdout+r.stderr)

    def test_missing_or_broken_guest_native_does_not_erase_real_spectator_receipt(self):
        for old,new in (("slot=6 text_id=251010034 state=0","slot=6 text_id=251010032 state=0"),
                        ("guid=29 ","guid=93 "),("mode=10 native_lock_query=1","mode=0 native_lock_query=0"),
                        ("epoch=8 load_starts=97","epoch=8 load_starts=1"),
                        ("kind=3 before_ms=11600","kind=3 before_ms=11615"),
                        ("identity_verified=0","identity_verified=1")):
            g=self.g.copy()
            if old == "guid=29 ": # A changed actor, not just a different local value for the entire run.
                i=next(j for j,line in enumerate(g) if "player_sample ms=12101" in line)
                g[i]=g[i].replace(old,new)
            else:g=[v.replace(old,new) for v in g]
            self.assertNotEqual(self.g,g)
            with self.subTest(old=old):
                self.assertEqual(self.verdict(g=g),{"host":"garage_active_observed","guest":"not_verified"})
        # Later closure within the follow-up must preserve only the earlier
        # spectator delivery. A single garage frame is never enough.
        for cut in ("observer=game_done value=1 thread=851 detail=0",
                    "observer=game_paused value=1 thread=851 detail=0",
                    "observer=load_started value=2 thread=851 detail=0"):
            g=self.g.copy();i=next(i for i,row in enumerate(g) if row.startswith("quest_observation sample=6 "))
            g.insert(i,cut)
            with self.subTest(cut=cut):self.assertEqual(self.verdict(g=g)["guest"],"not_verified")
        g=[v for v in self.g if not ("sample=7 " in v or "ms=1360" in v)]
        self.assertEqual(self.verdict(g=g)["guest"],"not_verified")
        # Mere native garage frames without the full locally bracketed Joe
        # transition, or a native transition rows with the wrong tick, fail independently.
        g=[v.replace("ms=12100", "ms=12130") if v.startswith("joe_local_observation status=done") else v for v in self.g]
        self.assertEqual(self.verdict(g=g)["guest"],"not_verified")
        g=[v for v in self.g if not v.startswith(("quest_","script_progress ","player_"))]
        self.assertEqual(self.verdict(g=g)["guest"],"not_verified")

    def test_explicit_retry_request_breaks_route_only_when_it_overlaps(self):
        markers=("restore_request sequence=1 entered_ms=6 returned_ms=7 thread=851 id=17 mode=2 operation_present=1 owner_match=1 world_verified=0 checkpoint_verified=0",
                 "attempt_trace local=2 phase=1 mode=2 world_verified=0 checkpoint_verified=0",
                 "save_load_call sequence=1 ms=7 thread=851 id=17 result=0 owner_match=1 world_verified=0 checkpoint_verified=0",
                 "attempt_trace malformed")
        for marker in markers:
            for role,rows in (("host",self.h),("guest",self.g)):
                target = "quest_observation sample=5 " if role=="host" else "quest_observation sample=6 "
                i=next(i for i,s in enumerate(rows) if s.startswith(target))
                for where,expected in ((i,"not_verified"),(0,"garage_active_observed"),(len(rows),"garage_active_observed")):
                    changed=rows.copy();changed.insert(where,marker)
                    v=self.verdict(h=changed) if role=="host" else self.verdict(g=changed)
                    with self.subTest(role=role,where=where,marker=marker.split()[0]):
                        self.assertEqual(v[role],expected)
                        self.assertEqual(v["guest" if role=="host" else "host"],"garage_active_observed")

    @unittest.skipUnless(shutil.which("gcc"), "native local formatter requires GCC")
    def test_phased_callbacks_need_actual_same_frame_actor_binding(self):
        lib = self.d/"private-formatter.so"
        subprocess.run(["gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
                        str(ROOT/"src/game/joe_local_preview.c"), "-o", str(lib)], check=True)
        write = ctypes.CDLL(str(lib)).CoopJoeLocalFormatRows
        write.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int, ctypes.c_uint32,
                          ctypes.c_uint64, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_uint32]
        write.restype = ctypes.c_int
        def emitted(status, load, ms, sample, epoch=8, actor=29):
            buf=ctypes.create_string_buffer(400)
            size=write(buf,len(buf),{"withdrawn":0,"active":1,"done":2,"failed":3}[status],
                       load,ms,sample,epoch,actor)
            self.assertEqual(size,len(buf.value))
            return buf.value.decode("ascii").splitlines()
        self.assertEqual(len(emitted("withdrawn",1,1000,2)),1)
        for metadata in ((0,8,29),(1201,8,29),(2,0,29),(2,8,0)):
            self.assertEqual(len(emitted("active",1,1000,*metadata)),1)
        def shifted(src, include=True):
            out=[];sample=0
            for row in src:
                header=re.match(r"quest_observation sample=(\d+) ",row)
                if header:sample=int(header[1])
                if row.startswith("joe_local_observation "):
                    m=pair.LOCAL.fullmatch(row)
                    state,ld,ms=m[1],int(m[2]),int(m[3])
                    # Actual sampled emission precedes a separately due progress
                    # and pose log. The raw Joe tick is unchanged.
                    preceding=out.pop()
                    self.assertTrue(preceding.startswith("script_progress "))
                    rows=emitted(state,ld,ms,sample)
                    self.assertEqual(rows[0],row)
                    out.extend(rows if include else rows[:1])
                    out.append(re.sub(r"ms=\d+",f"ms={ms+36}",preceding,count=1))
                elif row.startswith("player_sample "):
                    out.append(re.sub(r"ms=(\d+)",lambda m:f"ms={int(m[1])+40}",row,count=1))
                else:out.append(row)
            return out
        gh=shifted(self.h);gg=shifted(self.g)
        self.assertEqual(self.verdict(h=gh,g=gg),
                         {"host":"garage_active_observed","guest":"garage_active_observed"})
        self.assertEqual(self.verdict(g=shifted(self.g,False))["guest"],"not_verified")
        # Verify actual user entry point and that local binding data is not exported.
        hostfile,guestfile=self.d/"host-p",self.d/"guest-p"
        hostfile.write_text("\n".join(gh)+"\n");guestfile.write_text("\n".join(gg)+"\n")
        run=subprocess.run([sys.executable,str(ROOT/"scripts/joe_spectator_acceptance.py"),
            str(hostfile),str(guestfile),str(self.pkg),"--archive-sha256",self.sha,"--native-successor"],
            capture_output=True,text=True,check=True)
        result=json.loads(run.stdout)
        self.assertEqual(result["native_successor"]["guest"],"garage_active_observed")
        self.assertFalse(result["guest_engine_apply_verified"] or result["shared_physical_attempt_verified"])
        self.assertNotIn("actor=",run.stdout+run.stderr)
        self.assertNotIn("joe_frame_link",run.stdout+run.stderr)
        target=next(i for i,s in enumerate(gg) if s.startswith("joe_frame_link sample=4 "))
        for old,new in (("sample=4 ","sample=2 "),("ms=12100 ","ms=12101 "),
                        ("load_starts=97 ","load_starts=6 "),("epoch=8 ","epoch=3 "),
                        ("actor=29 ","actor=28 "),("status=done ","status=active "),("local_only=1","local_only=0")):
            g=gg.copy();g[target]=g[target].replace(old,new)
            with self.subTest(field=old):
                self.assertNotEqual(g,gg)
                self.assertEqual(self.verdict(g=g)["guest"],"not_verified")
        for added in (["some unrelated row"],[gg[target]]):
            g=gg[:target]+added+gg[target:]
            self.assertEqual(self.verdict(g=g)["guest"],"not_verified")
        g=gg.copy();del g[target];self.assertEqual(self.verdict(g=g)["guest"],"not_verified")
        # The same-sample row cannot authorize late or otherwise inconsistent context,
        # including a changed actor after the guest received the spectator status.
        for old,new in (("player_sample ms=12141","player_sample ms=12351"),
                        ("script_progress ms=12136","script_progress ms=12144"),
                        ("player_sample ms=12141 epoch=8 guid=29","player_sample ms=12141 epoch=8 guid=28")):
            g=[v.replace(old,new) for v in gg];self.assertNotEqual(g,gg)
            with self.subTest(context=old):self.assertEqual(self.verdict(g=g)["guest"],"not_verified")

    def test_guest_cannot_substitute_another_actor_while_waiting(self):
        # Guest keeps standing for several seconds after receipt and then progresses.
        # A mid-wait context change must not be attributed to the waiting guest.
        _,g=logs(self.token,guest_hit=9)
        self.assertEqual(self.verdict(g=g)["guest"],"garage_active_observed")
        i=next(i for i,s in enumerate(g) if s.startswith("player_sample ms=12601 "))
        g[i]=g[i].replace("guid=29 ", "guid=14 ")
        self.assertEqual(self.verdict(g=g)["guest"],"not_verified")
        _,g=logs(self.token,guest_hit=9)
        g=[s for s in g if not (s.startswith("joe_local_observation status=active ") and s.endswith("ms=12600"))]
        self.assertEqual(self.verdict(g=g)["guest"],"not_verified")

    def test_scope_episode_must_include_whole_native_followup(self):
        h=self.h.copy();i=next(i for i,r in enumerate(h) if r.startswith("quest_observation sample=5 "))
        h.insert(i,net("disconnected",9802300))
        self.assertEqual(self.verdict(h=h),{"host":"not_verified","guest":"garage_active_observed"})

if __name__=="__main__":unittest.main()
