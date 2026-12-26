# Servidor falso do Supabase, so na memoria e so neste PC: contas, perfis e fotos com as mesmas regras do docs/supabase.sql.
# Usado pelo test_telas_conta.py. O codigo do e-mail e sempre CODE, porque nenhum e-mail sai daqui.
import json, re, threading, uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs
CODE = "24681357"

class Cloud:
    def __init__(self):
        self.users, self.sessions, self.access, self.profiles, self.files, self.log, self.codes = {}, {}, {}, {}, {}, [], {}
        self.friends, self.beats, self.online = [], {}, {}   # friends: [quem pediu, quem recebeu, status]; online: o que cada um mostra
        self.rooms, self.members, self.invites = {}, {}, []   # sessoes: dono -> {id, code}; members: pessoa -> dono; convites: {id, de, para, status}
        self.on_answer = None; self.on_room = []; self.on_beat = []   # o que muda no servidor a cada "estou aqui": um item por vez, None = nada
        self.fail_password = 0   # quantas trocas de senha seguidas vao falhar
        cloud = self
        class H(BaseHTTPRequestHandler):
            def log_message(self, *a): pass
            def go(self):
                n = int(self.headers.get("Content-Length") or 0); raw = self.rfile.read(n); u = urlparse(self.path)
                cloud.log.append((self.command, self.path, dict(self.headers)))
                try: st, out = cloud.handle(self.command, u.path, parse_qs(u.query), raw, self.headers)
                except Exception as e: st, out = 500, {"code": 500, "error_code": "unexpected_failure", "msg": repr(e)}
                body = out if isinstance(out, bytes) else b"" if out is None else json.dumps(out).encode()
                self.send_response(st); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
            do_GET = do_POST = do_PUT = do_PATCH = do_DELETE = go
        self.srv = ThreadingHTTPServer(("127.0.0.1", 0), H); self.url = f"http://127.0.0.1:{self.srv.server_port}"
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()
    def add(self, email, pw, nick=None, ok=True):
        uid = str(uuid.uuid4()); self.users[email] = {"id": uid, "email": email, "pw": pw, "ok": ok, "lang": "en"}
        if nick: self.profiles[uid] = {"nickname": nick, "avatar_path": None}
        return uid
    def session(self, u):
        r, a = "ref-" + uuid.uuid4().hex, "acc-" + uuid.uuid4().hex; self.sessions[r] = u["id"]; self.access[a] = (u["id"], r)
        return 200, {"access_token": a, "expires_in": 3600, "refresh_token": r, "user": {"id": u["id"], "email": u["email"]}}
    def handle(self, m, p, q, raw, h):
        err = lambda st, c: (st, {"code": st, "error_code": c, "msg": c}); pg = lambda st, c, msg="": (st, {"code": c, "message": msg})
        if m == "GET" and p.startswith("/storage/v1/object/public/avatars/"):
            f = self.files.get(p.split("/avatars/")[1]); return (200, f) if f else (400, {"statusCode": "404"})
        if not (h.get("apikey") or "").startswith("sb_publishable_"): return err(401, "no_authorization")
        j = json.loads(raw) if raw and h.get("Content-Type") == "application/json" else {}
        tok = (h.get("Authorization") or "").replace("Bearer ", ""); uid, ref = self.access.get(tok, (None, None)); me = next((u for u in self.users.values() if u["id"] == uid), None)
        weak = lambda s: len(s) < 8
        if p == "/auth/v1/signup":
            if weak(j["password"]): return err(422, "weak_password")
            u = self.users.get(j["email"])
            if u and u["ok"]: return 200, {"id": str(uuid.uuid4()), "identities": []}
            if not u: self.add(j["email"], j["password"], ok=False); u = self.users[j["email"]]; u["lang"] = j["data"]["lang"]
            self.codes[j["email"]] = "signup"; return 200, {"id": u["id"], "identities": [{"id": "1"}]}
        if p == "/auth/v1/resend": self.codes[j["email"]] = j["type"]; return 200, {}
        if p == "/auth/v1/recover":
            if j["email"] in self.users: self.codes[j["email"]] = "recovery"
            return 200, {}
        if p == "/auth/v1/verify":
            if j["token"] != CODE or self.codes.get(j["email"]) != j["type"]: return err(403, "otp_expired")
            del self.codes[j["email"]]; u = self.users[j["email"]]; u["ok"] = True; return self.session(u)
        if p == "/auth/v1/token" and q["grant_type"] == ["password"]:
            u = self.users.get(j["email"])
            if not u or u["pw"] != j["password"]: return err(400, "invalid_credentials")
            return self.session(u) if u["ok"] else err(400, "email_not_confirmed")
        if p == "/auth/v1/token":
            owner = self.sessions.pop(j["refresh_token"], None); u = next((x for x in self.users.values() if x["id"] == owner), None)
            return self.session(u) if u else err(400, "refresh_token_not_found")
        if not me: return err(403, "bad_jwt")
        if p == "/auth/v1/user" and m == "PUT":
            if "password" in j:
                if self.fail_password: self.fail_password -= 1; return err(500, "unexpected_failure")
                if weak(j["password"]): return err(422, "weak_password")
                if j["password"] == me["pw"]: return err(422, "same_password")
                me["pw"] = j["password"]
            me["lang"] = j.get("data", {}).get("lang", me["lang"]); return 200, {"id": uid}
        if p == "/auth/v1/logout":
            for r in [r for r, o in self.sessions.items() if o == uid and q["scope"] == ["global"] or (r == ref) == (q["scope"] == ["local"])]: del self.sessions[r]
            return 204, None
        if p == "/rest/v1/profiles":
            if m == "GET": return 200, [self.profiles[uid]] if uid in self.profiles and q["id"] == ["eq." + uid] else []
            if "nickname" in j:
                if not re.fullmatch(r"[A-Za-z0-9_]{3,20}", j["nickname"]): return pg(400, "23514")
                if any(o != uid and v["nickname"].lower() == j["nickname"].lower() for o, v in self.profiles.items()): return pg(409, "23505", "profiles_nickname")
            if m == "POST":
                if uid in self.profiles: return pg(409, "23505", "profiles_pkey")
                self.profiles[uid] = {"nickname": j["nickname"], "avatar_path": None}; return 201, None
            if j.get("avatar_path") not in (None, f"{uid}/avatar.jpg", f"{uid}/avatar.png"): return pg(400, "23514")
            if uid in self.profiles and q["id"] == ["eq." + uid]: self.profiles[uid].update(j)
            return 204, None
        if p.startswith("/storage/v1/object/avatars/") and m == "POST":
            name = p.split("/avatars/")[1]
            if not name.startswith(uid + "/") or len(raw) > 512 * 1024 or h["Content-Type"] not in ("image/jpeg", "image/png"): return 400, {"statusCode": "403"}
            if name in self.files and h.get("x-upsert") != "true": return 400, {"statusCode": "409"}
            self.files[name] = raw; return 200, {"Key": name}
        if p == "/storage/v1/object/avatars" and m == "DELETE":
            for n in j["prefixes"]:
                if n.startswith(uid + "/"): self.files.pop(n, None)
            return 200, []
        link = lambda a, b: next((f for f in self.friends if {f[0], f[1]} == {a, b}), None)
        if p == "/rest/v1/rpc/my_friends":
            out = []
            for f in self.friends:
                if uid not in f[:2]: continue
                o = f[1] if f[0] == uid else f[0]; on = self.online.get(o) if f[2] == "accepted" else None
                out.append({"user_id": o, **self.profiles[o], "status": f[2], "incoming": f[1] == uid, "online": bool(on), "mode": on and on[0], "in_private": bool(on and on[1])})
            return 200, sorted(out, key=lambda x: x["nickname"])
        if p == "/rest/v1/rpc/search_people":
            q2 = j["prefix"].lower(); rel = lambda o: (lambda f: "none" if not f else "friend" if f[2] == "accepted" else "sent" if f[0] == uid else "received")(link(uid, o))
            return 200, [{"user_id": o, **v, "relation": rel(o)} for o, v in sorted(self.profiles.items(), key=lambda x: x[1]["nickname"].lower()) if len(q2) >= 3 and o != uid and v["nickname"].lower().startswith(q2)][:10]
        if p == "/rest/v1/rpc/request_friend":
            o = next((k for k, v in self.profiles.items() if v["nickname"].lower() == j["nick"].lower()), None)
            if not o: return pg(400, "P0001", "NICK_NOT_FOUND")
            f = link(uid, o)
            if f and f[1] == uid: f[2] = "accepted"
            if not f: f = [uid, o, "pending"]; self.friends.append(f)
            return 200, f[2]
        if p == "/rest/v1/rpc/heartbeat": self.beats[uid] = (j["new_mode"], j["is_private"]); f = self.on_beat.pop(0) if self.on_beat else None; f and f(); return 204, None
        if p == "/rest/v1/friendships" and m == "PATCH":
            f = next((f for f in self.friends if q["requester"] == ["eq." + f[0]] and q["addressee"] == ["eq." + f[1]] and f[1] == uid), None)
            if f: f[2] = "accepted"
            return 200, [{"status": "accepted"}] if f else []
        if p == "/rest/v1/friendships" and m == "DELETE":
            self.friends = [f for f in self.friends if uid not in f[:2] or f"and(requester.eq.{f[0]},addressee.eq.{f[1]})" not in q["or"][0]]; return 204, None
        room = lambda sid: next((o for o, r in self.rooms.items() if r["id"] == sid), None)
        def leave(u):   # quem sai conhece o codigo: ele muda
            o = self.members.pop(u, None)
            if o in self.rooms: self.rooms[o]["code"] = uuid.uuid4().hex
        if p == "/rest/v1/sessions":
            if m == "GET":
                f = self.on_room.pop(0) if self.on_room else None; f and f()
                o = uid if uid in self.rooms else self.members.get(uid)
                if o not in self.rooms: return 200, []
                r = self.rooms[o]; prof = lambda x: self.profiles[x]
                return 200, [{"id": r["id"], "owner": o, "code": r["code"], "boss": prof(o), "session_members": [{"user_id": u, "profiles": prof(u)} for u, b in self.members.items() if b == o],
                              "invites": [{"to_user": i["para"], "status": i["status"]} for i in self.invites if i["de"] == o and uid in (i["de"], i["para"])]}]
            if m == "DELETE":
                if uid in self.rooms and q["owner"] == ["eq." + uid]: del self.rooms[uid]; self.members = {u: o for u, o in self.members.items() if o != uid}; self.invites = [i for i in self.invites if i["de"] != uid]
                return 204, None
            if not re.fullmatch(r"[a-z0-9]{4,32}", j["code"]): return pg(400, "23514")
            if m == "PATCH":
                if uid in self.rooms and q["owner"] == ["eq." + uid]: self.rooms[uid]["code"] = j["code"]
                return 204, None
            if uid in self.rooms: return pg(409, "23505", "sessions_owner_key")
            leave(uid); self.rooms[uid] = {"id": str(uuid.uuid4()), "code": j["code"]}; return 201, [{"id": self.rooms[uid]["id"]}]
        if p == "/rest/v1/invites":
            if m == "GET": return 200, [{"id": i["id"], "from_user": i["de"]} for i in self.invites if i["para"] == uid and i["status"] == "pending"]
            if m == "DELETE": self.invites = [i for i in self.invites if not (i["de"] == uid and q["to_user"] == ["eq." + i["para"]])]; return 204, None
            f = link(uid, j["to_user"]); o = room(j["session_id"])
            if o != uid or not f or f[2] != "accepted" or self.members.get(j["to_user"]) == uid: return pg(403, "42501")
            if any(i["de"] == uid and i["para"] == j["to_user"] for i in self.invites): return pg(409, "23505")
            self.invites.append({"id": str(uuid.uuid4()), "de": uid, "para": j["to_user"], "status": "pending"}); return 201, None
        if p == "/rest/v1/rpc/answer_invite":
            if self.on_answer: self.on_answer()
            i = next((i for i in self.invites if i["id"] == j["invite"] and i["para"] == uid and i["status"] == "pending"), None)
            if not i: return pg(400, "P0001", "INVITE_NOT_FOUND")
            if not j["accept"]: i["status"] = "declined"; return 200, None
            if uid in self.rooms: return pg(400, "P0001", "END_YOUR_SESSION_FIRST")
            if self.members.get(uid) != i["de"]: leave(uid)
            self.invites.remove(i); self.members[uid] = i["de"]; return 200, self.rooms[i["de"]]["code"]
        if p == "/rest/v1/rpc/kick_member":
            if self.members.get(j["member"]) != uid: return pg(400, "P0001", "NOT_A_MEMBER")
            leave(j["member"]); self.rooms[uid]["code"] = j["new_code"]; return 204, None
        if p == "/rest/v1/session_members" and m == "DELETE":
            if q["user_id"] == ["eq." + uid]: leave(uid)
            return 204, None
        if p == "/rest/v1/rpc/delete_my_account":
            if any(n.startswith(uid + "/") for n in self.files): return pg(400, "P0001", "DELETE_AVATAR_FIRST")
            self.profiles.pop(uid, None); self.sessions = {r: o for r, o in self.sessions.items() if o != uid}; del self.users[me["email"]]; return 204, None
        return 404, {"code": "404"}
