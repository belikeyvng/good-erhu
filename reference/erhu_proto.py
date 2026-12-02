"""
Erhu physical-modelling prototype  (phase 1)
--------------------------------------------
String : digital waveguide, bow-string friction (McIntyre/Schumacher/Woodhouse
         style table, same structure as the classic STK bowed string)
Body   : parallel modal resonators standing in for the python-skin membrane
         and soundbox (placeholder modes - to be fitted to real recordings)
Player : pitch slides, scoops, vibrato with onset/drift, bow envelopes,
         attack scratch, hair noise, bow direction changes

Run:  python erhu_proto.py          -> writes WAVs to ./out
"""
import os
import sys
import numpy as np
from scipy.io import wavfile
from scipy.signal import lfilter

FS = 44100
rng = np.random.default_rng(7)

# bow drive constants (kept in the Schelleng-stable region; see sweep)
LEVEL_BASE, LEVEL_DYN = 0.06, 0.12
PRES_BASE, PRES_DYN, PRES_ATT = 0.42, 0.18, 0.22


# --------------------------------------------------------------------------
# helpers
# --------------------------------------------------------------------------
def cents(hz):
    return 1200.0 * np.log2(hz / 440.0)


def smoothstep(u):
    u = np.clip(u, 0.0, 1.0)
    return u * u * (3.0 - 2.0 * u)


def lowpass_noise(n, cutoff_hz, rms=1.0):
    """Gaussian noise through a one-pole lowpass, scaled to given rms."""
    x = rng.standard_normal(n)
    a = np.exp(-2.0 * np.pi * cutoff_hz / FS)
    y = lfilter([1.0 - a], [1.0, -a], x)
    return y / (np.std(y) + 1e-12) * rms


def one_pole_phase_delay(a, f_hz):
    """Phase delay (samples) of y = (1-a)x + a*y1 at frequency f."""
    w = 2.0 * np.pi * f_hz / FS
    phase = np.arctan2(a * np.sin(w), 1.0 - a * np.cos(w))
    return phase / w


# --------------------------------------------------------------------------
# performance layer: turn a note list into control signals
# --------------------------------------------------------------------------
def humanize_notes(notes, amount):
    """Timing, tuning and phrasing imperfections of a real player."""
    out = []
    for n in notes:
        m = dict(n)
        m["t"] = n["t"] + rng.normal(0, (0.006 if n.get("legato") else 0.010) * amount)
        if out:
            m["t"] = max(m["t"], out[-1]["t"] + 0.12)
        m["hz"] = n["hz"] * 2.0 ** (rng.normal(0, 5.0 * amount) / 1200.0)   # +-5 cents
        if "slide" in n:
            m["slide"] = n["slide"] * float(np.clip(rng.normal(1, 0.12 * amount), 0.7, 1.4))
        m["settle"] = rng.normal(0, 9.0 * amount)    # lands a bit off, then corrects
        out.append(m)
    for i, m in enumerate(out):
        orig_end = notes[i]["t"] + notes[i]["dur"]
        if i + 1 < len(out) and out[i + 1].get("legato"):
            m["dur"] = out[i + 1]["t"] - m["t"]
        else:
            m["dur"] = max(0.12, orig_end + rng.normal(0, 0.012 * amount) - m["t"])
    return out


def build_controls(notes, total_dur, human=0.0, v3=False):
    if human > 0:
        notes = humanize_notes(notes, human)
    N = int(total_dur * FS)
    t = np.arange(N) / FS

    # ---- pitch (in cents re 440) -----------------------------------------
    pc = np.zeros(N)
    starts = [int(n["t"] * FS) for n in notes]
    for i, n in enumerate(notes):
        s = starts[i]
        e = starts[i + 1] if i + 1 < len(notes) else N
        if i == 0:
            pc[:s] = cents(n["hz"])
        pc[s:e] = cents(n["hz"])
        if i > 0:
            prev = cents(notes[i - 1].get("end_hz", notes[i - 1]["hz"]))
            cur = cents(n["hz"])
            st = n.get("slide", 0.008 if not n.get("legato") else 0.12)
            m = int(st * FS)
            u = np.arange(min(m, e - s)) / max(m, 1)
            ov = n.get("overshoot", 0.008)
            pc[s:s + len(u)] = prev + (cur - prev) * (smoothstep(u) + ov * np.sin(np.pi * u))
        if "scoop" in n:
            from_c = cents(n["scoop"][0])
            dur = n["scoop"][1]
            cur = cents(n["hz"])
            m = int(dur * FS)
            u = np.arange(min(m, e - s)) / max(m, 1)
            pc[s:s + len(u)] = from_c + (cur - from_c) * smoothstep(u)
        if "glide" in n:
            off, dur, to_hz = n["glide"]
            g0 = s + int(off * FS)
            m = int(dur * FS)
            u = np.arange(min(m, max(e - g0, 0))) / max(m, 1)
            a0 = cents(n["hz"])
            a1 = cents(to_hz)
            pc[g0:g0 + len(u)] = a0 + (a1 - a0) * smoothstep(u)
            pc[g0 + len(u):e] = a1
        if n.get("settle"):   # human: lands slightly off, corrects in ~90 ms
            k = np.arange(e - s) / FS
            pc[s:e] += n["settle"] * np.exp(-k / 0.09)

    # ---- vibrato -----------------------------------------------------------
    vib_depth = np.zeros(N)
    for n in notes:
        d = n.get("vib", 0.0)
        if d <= 0:
            continue
        s = int(n["t"] * FS)
        e = int((n["t"] + n["dur"]) * FS)
        delay = n.get("vib_delay", 0.35)
        rise = n.get("vib_rise", 0.35)
        seg_t = (np.arange(s, min(e, N)) - s) / FS
        env = smoothstep((seg_t - delay) / rise)
        tail = smoothstep((n["dur"] - seg_t) / 0.08)
        vib_depth[s:min(e, N)] = np.maximum(vib_depth[s:min(e, N)], d * env * tail)
    rate = 5.4 + lowpass_noise(N, 0.4, 0.35)
    phi = 2.0 * np.pi * np.cumsum(rate) / FS
    lfo = np.sin(phi) + 0.12 * np.sin(2 * phi + 0.6)
    depth_wobble = 1.0 + lowpass_noise(N, 0.7, 0.10)
    vib = vib_depth * depth_wobble * lfo

    jitter = lowpass_noise(N, 9.0, 1.2) + lowpass_noise(N, 0.6, 2.5)
    total_c = pc + vib + jitter
    f0 = 440.0 * 2.0 ** (total_c / 1200.0)

    # ---- bow strokes -------------------------------------------------------
    strokes = []
    for n in notes:
        if n.get("legato") and strokes:
            strokes[-1].append(n)
        else:
            strokes.append([n])
    vel = np.zeros(N)
    amp = np.zeros(N)                 # bow-speed envelope without tremolo/noise
    pres = np.full(N, 0.45)
    hair = np.zeros(N)
    burst = np.zeros(N)               # bow-change thump / rosin burst
    direction = 1.0
    for g in strokes:
        t0 = g[0]["t"]
        t1 = g[-1]["t"] + g[-1]["dur"]
        s = int(t0 * FS)
        e = min(int(t1 * FS), N)
        tt = (np.arange(s, e) - s) / FS
        dur = t1 - t0
        att = g[0].get("att", 0.06)
        rel = g[-1].get("rel", 0.10)
        dyn = g[0].get("vel", 0.7)
        swell = g[0].get("swell", 0.15)
        dynf = min(1.0, dyn / 0.7) if v3 else 1.0
        scratch = 1.0
        if human > 0 and rng.random() < 0.15 * human and not g[0].get("legato"):
            scratch = 1.7             # occasional scratchy attack
        bite = 0.25 * dynf
        env = smoothstep(tt / att)
        env *= 1.0 + bite * np.exp(-np.maximum(tt - att, 0) / 0.07) * (tt >= att * 0.5)
        u = tt / max(dur, 1e-3)
        env *= 1.0 + swell * np.sin(np.pi * u)
        env *= smoothstep((dur - tt) / rel)
        for n in g[1:]:
            acc = 0.07 * np.exp(-np.maximum(tt - (n["t"] - t0), 0) / 0.09) * (tt >= n["t"] - t0)
            env += acc * dynf
        if v3 and dyn < 0.7:
            level = (LEVEL_BASE + LEVEL_DYN * 0.7) * (dyn / 0.7) ** 1.3
        else:
            level = LEVEL_BASE + LEVEL_DYN * dyn
        amp[s:e] += level * env

        # tremolo = rapid bow reversals (passes through zero each time)
        trem = g[0].get("trem")
        if trem:
            r = (trem / 2.0) * (1.0 + lowpass_noise(e - s, 2.0, 0.05 * (1.0 + human)))   # trem = bow strokes / second
            ph = 2.0 * np.pi * np.cumsum(r) / FS + rng.uniform(0, 0.5)
            wave = np.tanh(3.0 * np.sin(ph)) / np.tanh(3.0)
            cyc = np.floor(ph / np.pi).astype(int)
            wave *= rng.uniform(0.88, 1.08, cyc.max() + 2)[cyc]   # uneven stroke sizes
            dirn = wave
            rev = (1.0 - np.abs(wave)) ** 2    # bow turning: rosin/hair noise
        else:
            dirn = direction
            rev = 0.0
        v = dirn * level * env * (1.0 + 0.04 * vib_depth[s:e] / 30.0 * lfo[s:e])
        vel[s:e] += v
        pbump = PRES_ATT * (0.4 + 0.6 * dynf) * scratch
        pres[s:e] = (PRES_BASE + PRES_DYN * dyn) + pbump * np.exp(-tt / 0.06) + 0.05 * np.sin(np.pi * u)
        hair[s:e] = (0.55 * scratch * np.exp(-tt / 0.05) + 0.25
                     + 0.4 * np.exp(-np.maximum(dur - tt, 0) / 0.05) + 0.5 * rev)
        hair[s:e] *= np.abs(env) / (np.max(np.abs(env)) + 1e-9)
        if human > 0 and not g[0].get("legato"):
            k = np.arange(min(int(0.08 * FS), e - s)) / FS
            burst[s:s + len(k)] += (0.15 + 0.85 * dynf ** 1.5) * np.exp(-k / 0.014)
        direction = -direction

    if human > 0:
        pres = np.clip(pres + lowpass_noise(N, 1.5, 0.025 * human), 0.2, 0.9)
        vel = vel * (1.0 + lowpass_noise(N, 3.0, 0.03 * human))
    vel = vel * (1.0 + lowpass_noise(N, 2500.0, 0.025))

    # how fast the finger is moving (for slide rustle)
    slide_rate = np.abs(np.gradient(pc)) * FS            # cents / s
    slide_rate = lfilter([0.02], [1.0, -0.98], slide_rate)
    extras = dict(amp=amp, burst=burst, slide_rate=slide_rate)
    return f0, vel, pres, hair, vib_depth, N, extras


# --------------------------------------------------------------------------
# the string: bowed waveguide
# --------------------------------------------------------------------------
def run_string(f0, vel, pres, open_hz, beta0=0.14, track_beta=None,
               a_bridge=0.30, g_bridge=0.994, a_nut=0.25, g_nut=0.985):
    N = len(f0)
    M = (1 << 12) - 1
    bb = [0.0] * (M + 1)      # bridge-side delay (bow -> bridge -> bow)
    nb = [0.0] * (M + 1)      # nut/finger-side delay (bow -> finger -> bow)
    wb = wn = 0

    L_open = FS / open_hz
    d_bridge = beta0 * L_open  # bow-to-bridge distance is fixed physically
    a_b_arr = np.broadcast_to(np.asarray(a_bridge, dtype=float), (N,)).copy()

    # loop delay minus filter group delay so pitch lands on target
    comp = one_pole_phase_delay(a_b_arr, f0) + one_pole_phase_delay(a_nut, f0)
    Ltot_arr = FS / f0 - comp
    Ltot = Ltot_arr.tolist()
    dbl = (track_beta * Ltot_arr).tolist() if track_beta else None
    abl = a_b_arr.tolist()
    slope = (5.0 - 4.0 * np.clip(pres, 0.05, 0.98)).tolist()
    vel = vel.tolist()

    out = [0.0] * N
    lpb = lpn = 0.0
    an = a_nut
    gb, gn = g_bridge, g_nut
    inv6 = 1.0 / 6.0

    for n in range(N):
        db = dbl[n] if dbl else d_bridge
        ab = abl[n]
        dn = Ltot[n] - db
        if dn < 3.0:
            dn = 3.0

        # --- read bridge delay (cubic Lagrange) ---
        p = wb - db
        i = int(p // 1)
        t = p - i
        c0 = -t * (t - 1) * (t - 2) * inv6
        c1 = (t + 1) * (t - 1) * (t - 2) * 0.5
        c2 = -(t + 1) * t * (t - 2) * 0.5
        c3 = (t + 1) * t * (t - 1) * inv6
        bo = c0 * bb[(i - 1) & M] + c1 * bb[i & M] + c2 * bb[(i + 1) & M] + c3 * bb[(i + 2) & M]

        # --- read nut delay ---
        p = wn - dn
        i = int(p // 1)
        t = p - i
        c0 = -t * (t - 1) * (t - 2) * inv6
        c1 = (t + 1) * (t - 1) * (t - 2) * 0.5
        c2 = -(t + 1) * t * (t - 2) * 0.5
        c3 = (t + 1) * t * (t - 1) * inv6
        no = c0 * nb[(i - 1) & M] + c1 * nb[i & M] + c2 * nb[(i + 1) & M] + c3 * nb[(i + 2) & M]

        # --- terminations ---
        lpb = (1.0 - ab) * bo + ab * lpb
        bridge_refl = -gb * lpb
        lpn = (1.0 - an) * no + an * lpn
        nut_refl = -gn * lpn

        # --- bow-string friction ---
        string_v = bridge_refl + nut_refl
        vd = vel[n] - string_v
        s = (vd + 0.001) * slope[n]
        tab = (abs(s) + 0.75) ** -4
        if tab > 0.98:
            tab = 0.98
        elif tab < 0.01:
            tab = 0.01
        nv = vd * tab

        nb[wn & M] = bridge_refl + nv
        bb[wb & M] = nut_refl + nv
        wn += 1
        wb += 1
        out[n] = bo

    return np.array(out)


# --------------------------------------------------------------------------
# body: skin membrane + soundbox as parallel resonators (PLACEHOLDER MODES)
# --------------------------------------------------------------------------
BODY_MODES = [  # (Hz, Q, gain)  v2: thin + sharp, little energy below ~500 Hz
    (350, 6, 0.10),
    (700, 8, 0.25),
    (1100, 7, 0.60),
    (1600, 6, 1.00),   # nasal band
    (2300, 5, 1.10),
    (3200, 4, 0.90),
    (4400, 3, 0.60),
    (5800, 3, 0.35),
]


def biquad_bandpass(f, Q):
    w0 = 2 * np.pi * f / FS
    alpha = np.sin(w0) / (2 * Q)
    b = np.array([alpha, 0.0, -alpha])
    a = np.array([1 + alpha, -2 * np.cos(w0), 1 - alpha])
    return b / a[0], a / a[0]


def apply_body(x, direct=0.15):
    # remove DC/sub-rumble
    b, a = np.array([1.0, -1.0]), np.array([1.0, -0.995])
    x = lfilter(b, a, x)
    y = direct * x
    for f, Q, g in BODY_MODES:
        bq, aq = biquad_bandpass(f, Q)
        y += g * lfilter(bq, aq, x)
    # thin it out: 2nd-order high-pass ~330 Hz (removes the fat low end that
    # makes low notes sound thick), plus a gentle presence lift
    from scipy.signal import butter
    bh, ah = butter(2, 330 / (FS / 2), "highpass")
    y = lfilter(bh, ah, y)
    bp, ap_ = biquad_bandpass(3000, 1.0)
    y = y + 0.35 * lfilter(bp, ap_, y)
    return y


# --------------------------------------------------------------------------
# render one clip
# --------------------------------------------------------------------------
def render(notes, total_dur, open_hz, label, drive=1.0, human=0.0, v3=False):
    """v3=True : bow tracks string length (stable at any speed), dynamic timbre
                 (darker/breathier when soft). human>0 adds player imperfections."""
    f0, vel, pres, hair, vib_depth, N, ex = build_controls(notes, total_dur, human=human, v3=v3)
    vel = vel * drive   # lower string tolerates less bow speed before octave-jumping
    print(f"  rendering {label}: {N / FS:.1f}s ...", flush=True)
    amp = ex["amp"]
    a_sm = np.exp(-2.0 * np.pi * 15.0 / FS)
    amp_s = lfilter([1.0 - a_sm], [1.0, -a_sm], amp)
    if v3:
        # soft playing = darker bridge termination (rounded Helmholtz corner)
        soft = np.clip(1.0 - amp_s / 0.13, 0.0, 1.0)
        a_bridge = 0.30 + 0.38 * soft
        dry = run_string(f0, vel, pres, open_hz, track_beta=0.14, a_bridge=a_bridge)
    else:
        dry = run_string(f0, vel, pres, open_hz)
    nz = rng.standard_normal(N)
    nz = lfilter([1, -1], [1, -0.6], nz)  # tilt to highs
    if v3:
        nf = 1.0 + 0.7 * (1.0 - np.clip(amp_s / 0.13, 0.0, 1.0))   # a little breathier when soft
        dry = dry + 0.010 * nz * hair * amp / 0.144 * nf
    else:
        dry = dry + 0.010 * nz * hair * np.abs(vel) / (np.max(np.abs(vel)) + 1e-9)
    if human > 0:
        # bow-change thump / rosin burst
        bn = lfilter([1, -1], [1, -0.5], rng.standard_normal(N))
        dry = dry + 0.012 * ex["burst"] * bn
        # finger rustle while sliding along the string
        fn = lowpass_noise(N, 3500.0, 1.0) - lowpass_noise(N, 500.0, 1.0)
        dry = dry + 0.004 * human * fn * np.clip(ex["slide_rate"] / 1500.0, 0, 1.5) \
            * np.clip(amp_s / 0.10, 0, 1.2)
    check_octave(dry, f0, vel, label)   # check the raw string, before body filtering
    y = apply_body(dry)
    if v3:
        # soft playing is mellower: crossfade towards a low-passed copy as bow speed drops
        from scipy.signal import butter
        bl, al = butter(2, 2200 / (FS / 2), "lowpass")
        m = 0.75 * np.clip(1.0 - amp_s / 0.13, 0.0, 1.0)
        y = (1.0 - m) * y + m * lfilter(bl, al, y)
    return y


def check_octave(y, f0, vel, label, win=8192, hop=0.2):
    """Warn if the string leaves its fundamental (octave jump / flageolet)."""
    bad = 0
    tot = 0
    vmax = np.max(np.abs(vel)) + 1e-9
    for s in range(0, len(y) - win, int(hop * FS)):
        if np.max(np.abs(vel[s:s + win])) < 0.35 * vmax:
            continue
        fm = float(np.mean(f0[s:s + win]))
        seg = y[s:s + win] * np.hanning(win)
        sp = np.abs(np.fft.rfft(seg))
        fr = np.fft.rfftfreq(win, 1 / FS)
        pk = lambda f, w: sp[(fr > f - w) & (fr < f + w)].max()
        w = 0.04 * fm
        tot += 1
        if pk(fm, w) < 0.3 * pk(2 * fm, w):
            bad += 1
    print(f"    octave-jump check: {bad}/{tot} bad windows", "(OK)" if bad == 0 else "<-- PROBLEM")


# --------------------------------------------------------------------------
# test material
# --------------------------------------------------------------------------
D5, E5, Fs5, A5, B5 = 587.33, 659.26, 739.99, 880.0, 987.77
A4, B4, E4_, D4 = 440.0, 493.88, 329.63, 293.66


def clip_long_tone():
    notes = [dict(t=0.15, dur=4.6, hz=B4, vib=30, vib_delay=0.9, vel=0.7,
                  swell=0.35, att=0.09, rel=0.25)]
    return render(notes, 5.2, open_hz=A4, label="01 long tone B4 + vibrato")


def clip_slides():
    notes = [
        dict(t=0.15, dur=1.0, hz=A4, vib=0, vel=0.65, att=0.07),
        dict(t=1.15, dur=1.0, hz=E5, legato=True, slide=0.75, vib=22, vib_delay=0.35),
        dict(t=2.15, dur=1.1, hz=A4, legato=True, slide=0.65, vib=0, rel=0.15),
        # fast rising gliss ("neigh") up an octave, then a held note with vibrato
        dict(t=3.6, dur=0.9, hz=A4, vel=0.8, att=0.05, glide=(0.1, 0.60, A5 * 0.98)),
        dict(t=4.5, dur=1.6, hz=A5, legato=True, slide=0.10, vib=34, vib_delay=0.3, rel=0.25),
    ]
    return render(notes, 6.7, open_hz=A4, label="02 slides up/down + gliss")


def clip_phrase():
    notes = [
        dict(t=0.15, dur=0.55, hz=D5, vel=0.7, vib=12, vib_delay=0.2, att=0.05),
        dict(t=0.70, dur=0.45, hz=E5, legato=True, slide=0.13),
        dict(t=1.15, dur=0.45, hz=Fs5, legato=True, slide=0.15),
        # new bow, scooped up into the note (typical erhu portamento)
        dict(t=1.75, dur=1.00, hz=A5, vel=0.85, scoop=(Fs5 * 0.97, 0.16),
             vib=30, vib_delay=0.35, swell=0.25),
        dict(t=2.75, dur=0.40, hz=Fs5, legato=True, slide=0.15),
        dict(t=3.15, dur=0.40, hz=E5, legato=True, slide=0.15),
        # long final note, vibrato, fall-off at the end
        dict(t=3.85, dur=1.7, hz=D5, vel=0.7, scoop=(A4 * 1.12, 0.14), vib=30,
             vib_delay=0.4, swell=0.3, rel=0.35, glide=(1.25, 0.4, D5 * 0.90)),
    ]
    return render(notes, 6.0, open_hz=A4, label="03 phrase (slur, scoop, fall-off)")


def clip_low():
    notes = [
        dict(t=0.15, dur=1.3, hz=D4, vel=0.7, vib=24, vib_delay=0.5, swell=0.25, att=0.07),
        dict(t=1.45, dur=0.9, hz=E4_, legato=True, slide=0.16, vib=14, vib_delay=0.3),
        dict(t=2.65, dur=1.4, hz=A4, vel=0.75, scoop=(E4_ * 0.98, 0.18), vib=28,
             vib_delay=0.45, swell=0.25),
        dict(t=4.05, dur=1.3, hz=D4, legato=True, slide=0.5, vib=20, vib_delay=0.3, rel=0.25),
    ]
    return render(notes, 5.6, open_hz=D4, label="04 low register on D string", drive=0.58)


def clip_soft():
    """Soft dynamics, gentle attacks. A string, bow tracking + humanized."""
    notes = [
        dict(t=0.2, dur=1.1, hz=D5, vel=0.18, att=0.16, vib=12, vib_delay=0.4, swell=0.15),
        dict(t=1.30, dur=0.7, hz=E5, legato=True, slide=0.16, vel=0.18),
        dict(t=2.0, dur=0.7, hz=Fs5, legato=True, slide=0.18),
        # messa di voce: pp -> mp -> pp on one long note
        dict(t=2.95, dur=2.6, hz=A5, vel=0.22, att=0.20, swell=1.6, vib=20, vib_delay=0.6,
             rel=0.5, scoop=(Fs5 * 0.985, 0.2)),
        dict(t=5.8, dur=1.0, hz=Fs5, vel=0.14, att=0.18, vib=10, vib_delay=0.5, rel=0.5),
        dict(t=6.8, dur=1.8, hz=D5, legato=True, slide=0.25, vib=14, vib_delay=0.5, rel=0.7),
    ]
    return render(notes, 8.9, open_hz=A4, label="05 soft / pp phrase", human=0.6, v3=True)


def clip_tremolo():
    """Tremolo = fast bow reversals. Loud -> soft, and a slur under tremolo."""
    notes = [
        dict(t=0.2, dur=2.3, hz=B4, trem=11.0, vel=0.55, att=0.10, swell=1.0, rel=0.25),
        dict(t=2.75, dur=1.0, hz=E5, trem=15.0, vel=0.25, att=0.12, swell=0.2),
        dict(t=3.75, dur=1.5, hz=A5, legato=True, slide=0.4, vib=0, rel=0.4),
    ]
    return render(notes, 5.7, open_hz=A4, label="06 tremolo", human=0.6, v3=True)


def clip_phrase_human():
    """Same notes as clip 03, but with bow tracking + human imperfections."""
    notes = [
        dict(t=0.15, dur=0.55, hz=D5, vel=0.7, vib=12, vib_delay=0.2, att=0.05),
        dict(t=0.70, dur=0.45, hz=E5, legato=True, slide=0.13),
        dict(t=1.15, dur=0.45, hz=Fs5, legato=True, slide=0.15),
        dict(t=1.75, dur=1.00, hz=A5, vel=0.85, scoop=(Fs5 * 0.97, 0.16),
             vib=30, vib_delay=0.35, swell=0.25),
        dict(t=2.75, dur=0.40, hz=Fs5, legato=True, slide=0.15),
        dict(t=3.15, dur=0.40, hz=E5, legato=True, slide=0.15),
        dict(t=3.85, dur=1.7, hz=D5, vel=0.7, scoop=(A4 * 1.12, 0.14), vib=30,
             vib_delay=0.4, swell=0.3, rel=0.35, glide=(1.25, 0.4, D5 * 0.90)),
    ]
    return render(notes, 6.0, open_hz=A4, label="07 phrase humanized", human=1.0, v3=True)


def clip_soft_low():
    notes = [
        dict(t=0.2, dur=1.4, hz=D4, vel=0.2, att=0.16, vib=16, vib_delay=0.5, swell=0.3),
        dict(t=1.6, dur=0.9, hz=E4_, legato=True, slide=0.22, vel=0.2, vib=10, vib_delay=0.3),
        dict(t=2.85, dur=1.6, hz=A4, vel=0.28, att=0.18, scoop=(E4_ * 0.985, 0.22),
             vib=20, vib_delay=0.5, swell=0.8, rel=0.4),
        dict(t=4.6, dur=1.6, hz=D4, legato=True, slide=0.5, vib=14, vib_delay=0.3, rel=0.6),
    ]
    return render(notes, 6.4, open_hz=D4, label="08 soft low register (D string)", human=0.6, v3=True)


if __name__ == "__main__":
    outdir = sys.argv[1] if len(sys.argv) > 1 else "out"
    os.makedirs(outdir, exist_ok=True)
    legacy = {
        "01_long_tone_vibrato": clip_long_tone(),
        "02_slides_and_gliss": clip_slides(),
        "03_phrase": clip_phrase(),
        "04_low_register": clip_low(),
    }
    new = {
        "05_soft_phrase": clip_soft(),
        "06_tremolo": clip_tremolo(),
        "07_phrase_humanized": clip_phrase_human(),
        "08_soft_low_register": clip_soft_low(),
    }
    ref_gain = None
    for name, sig in legacy.items():
        # match loudness across the original clips (rms), then guard the peak
        gain = 0.16 / (np.sqrt(np.mean(sig ** 2)) + 1e-12)
        gain = min(gain, 0.85 / np.max(np.abs(sig)))
        if name == "03_phrase":
            ref_gain = gain
        wavfile.write(os.path.join(outdir, name + ".wav"), FS,
                      np.int16(np.clip(sig * gain, -1, 1) * 32767))
        print("wrote", name + ".wav")
    for name, sig in new.items():
        # new clips use the SAME gain as 03_phrase so soft really is quieter
        gain = min(ref_gain, 0.85 / np.max(np.abs(sig)))
        wavfile.write(os.path.join(outdir, name + ".wav"), FS,
                      np.int16(np.clip(sig * gain, -1, 1) * 32767))
        print("wrote", name + ".wav", f"(rms {np.sqrt(np.mean((sig*gain)**2)):.3f})")
