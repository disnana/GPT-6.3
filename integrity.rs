// Only the Rust simulation can award progression. C gets a disposable view for
// rendering. The live session never reads gameplay values back from that view.
use super::*;
use std::cell::RefCell;

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Profile {
    shards: i32,
    level: [i32; 3],
    music: i32,
    volume: i32,
    assist: i32,
    quality: i32,
    best: i32,
    mastery: [u8; 100],
}
impl Default for Profile {
    fn default() -> Self {
        Self {
            shards: 0,
            level: [0; 3],
            music: 6,
            volume: 7,
            assist: 0,
            quality: 1,
            best: 0,
            mastery: [b'0'; 100],
        }
    }
}
impl Profile {
    pub fn parse(bytes: &[u8]) -> Option<Self> {
        let mut fields = std::str::from_utf8(bytes).ok()?.split_ascii_whitespace();
        if fields.next()? != "GB1" {
            return None;
        }
        let mut a = [0; 9];
        for (x, max) in a
            .iter_mut()
            .zip([1000000, 10, 10, 10, 10, 10, 1, 2, 1000000])
        {
            *x = fields.next()?.parse().ok()?;
            if !(0..=max).contains(x) {
                return None;
            }
        }
        let mut p = Self {
            shards: a[0],
            level: [a[1], a[2], a[3]],
            music: a[4],
            volume: a[5],
            assist: a[6],
            quality: a[7],
            best: a[8],
            ..Self::default()
        };
        if let Some(tag) = fields.next() {
            let bits = fields.next()?.as_bytes();
            if tag != "M1"
                || bits.len() != 100
                || !bits.iter().all(|x| matches!(x, b'0' | b'1'))
                || fields.next().is_some()
            {
                return None;
            }
            p.mastery.copy_from_slice(bits);
        }
        Some(p)
    }
    pub fn encode(&self) -> Vec<u8> {
        format!(
            "GB1 {} {} {} {} {} {} {} {} {}\nM1 {}\n",
            self.shards,
            self.level[0],
            self.level[1],
            self.level[2],
            self.music,
            self.volume,
            self.assist,
            self.quality,
            self.best,
            String::from_utf8_lossy(&self.mastery)
        )
        .into_bytes()
    }
    fn upgrade(&mut self, n: usize) -> bool {
        if n >= 3 || self.level[n] >= 10 || self.shards <= self.level[n] {
            return false;
        }
        self.level[n] += 1;
        self.shards -= self.level[n];
        true
    }
}

// At a frame boundary the simulation, the checkpoint and the renderer should
// agree. Repair one inconsistent copy without treating the renderer as input.
struct Checkpoint {
    game: Game,
    profile: Profile,
    attempt_hits: i32,
}
struct Session {
    checkpoint: Box<Checkpoint>,
    store: save::Store,
    profile: Profile,
    game: Game,
    attempt_hits: i32,
    dirty: bool,
}
impl Session {
    fn begin(&mut self, seed: i32, hero: i32, duel: i32, practice: i32) {
        let [a, b, c] = if practice != 0 {
            [0; 3]
        } else {
            self.profile.level
        };
        let g = &mut self.game;
        reset(g, seed, a, b, c);
        if duel != 0 || practice != 0 {
            action(g, 7);
        }
        action(g, 8 + hero.clamp(0, 2));
        if practice != 0 {
            g.phase = 0;
            g.practice = practice.clamp(1, 100);
            g.cd = 0.01;
            g.gold = 0;
            g.mana = 100.;
        }
        self.attempt_hits = 0;
    }
    fn step(&mut self, mut input: Input, dt: f32) {
        if !dt.is_finite()
            || dt <= 0.
            || dt > 0.1
            || ![input.movement.x, input.movement.z, input.aim.x, input.aim.z]
                .iter()
                .all(|x| x.is_finite())
        {
            return;
        }
        let steps = (dt * 120.).ceil() as i32;
        let g = &mut self.game;
        for _ in 0..steps {
            let (phase, timer) = (g.phase, g.timer);
            simulate(g, input, dt / steps as f32);
            input.smite = 0;
            input.sanctuary = 0;
            input.build = 0;
            input.dash = 0;
            input.ult = 0;
            if g.practice != 0 {
                if timer <= 0. && g.timer > 0. {
                    self.attempt_hits = g.hits;
                }
                if timer > 0. && g.timer <= 0. && self.attempt_hits == g.hits {
                    let mark = &mut self.profile.mastery[(g.practice - 1) as usize];
                    if *mark == b'0' {
                        *mark = b'1';
                        self.dirty = true;
                        g.emit(26);
                    }
                }
            } else if phase == 0 && g.phase == 3 && g.god.hp == 0. {
                self.profile.shards = self.profile.shards.saturating_add(g.stage).min(1000000);
                self.profile.best = self.profile.best.max(g.stage).min(1000000);
                self.dirty = true;
            }
        }
    }
    fn commit(&mut self) {
        self.checkpoint.game = self.game;
        self.checkpoint.profile = self.profile;
        self.checkpoint.attempt_hits = self.attempt_hits;
    }
    fn reconcile(&mut self, view: &mut Game, p: &mut Profile) -> bool {
        let c = &self.checkpoint;
        let changed = *view != self.game
            || c.game != self.game
            || *p != self.profile
            || c.profile != self.profile
            || self.attempt_hits != c.attempt_hits;
        if !changed {
            return false;
        }
        // A frame is committed only after authorized Rust simulation calls.
        // Two disagreeing live copies do not establish a new trusted state.
        if self.game != c.game {
            self.game = c.game;
        }
        if self.profile != c.profile {
            self.profile = c.profile;
        }
        self.attempt_hits = c.attempt_hits;
        *view = self.game;
        *p = self.profile;
        self.commit();
        true
    }
}
thread_local! {static LIVE:RefCell<Option<Session>>=const {RefCell::new(None)};}
fn live<R>(f: impl FnOnce(&mut Session) -> R) -> R {
    LIVE.with(|cell| f(cell.borrow_mut().as_mut().expect("session initialized")))
}
#[no_mangle]
pub extern "C" fn profile_size() -> i32 {
    std::mem::size_of::<Profile>() as i32
}
#[no_mangle]
pub extern "C" fn live_load(view: &mut Game, p: &mut Profile) -> i32 {
    let directory = match std::env::current_exe() {
        Ok(path) => path,
        Err(_) => return -1,
    };
    let Some(parent) = directory.parent() else {
        return -1;
    };
    let (store, profile, status) = save::Store::load(parent);
    *p = profile.unwrap_or_default();
    LIVE.with(|cell| {
        *cell.borrow_mut() = Some(Session {
            checkpoint: Box::new(Checkpoint {
                game: *view,
                profile: *p,
                attempt_hits: 0,
            }),
            store,
            profile: *p,
            game: *view,
            attempt_hits: 0,
            dirty: status == 1 || status == 2,
        })
    });
    status
}
#[no_mangle]
pub extern "C" fn live_sync(view: &mut Game, p: &mut Profile) -> i32 {
    live(|s| s.reconcile(view, p) as i32)
}
#[no_mangle]
pub extern "C" fn live_commit() {
    live(Session::commit);
}
#[no_mangle]
pub extern "C" fn live_start(view: &mut Game, seed: i32, hero: i32, duel: i32, practice: i32) {
    live(|s| {
        s.begin(seed, hero, duel, practice);
        *view = s.game;
    })
}
#[no_mangle]
pub extern "C" fn live_action(view: &mut Game, key: i32) {
    live(|s| {
        if matches!(key,1..=6|11..=12) {
            action(&mut s.game, key);
        }
        *view = s.game;
    })
}
#[no_mangle]
pub extern "C" fn live_step(view: &mut Game, i: Input, dt: f32) {
    live(|s| {
        s.step(i, dt);
        *view = s.game;
    })
}
#[no_mangle]
pub extern "C" fn live_clear_events(view: &mut Game) {
    live(|s| s.game.events = 0);
    view.events = 0;
}
#[no_mangle]
pub extern "C" fn live_upgrade(n: i32) -> i32 {
    live(|s| {
        let ok = s.profile.upgrade(n as usize);
        s.dirty |= ok;
        ok as i32
    })
}
#[no_mangle]
pub extern "C" fn live_options(music: i32, volume: i32, assist: i32, quality: i32) {
    live(|s| {
        s.profile.music = music.clamp(0, 10);
        s.profile.volume = volume.clamp(0, 10);
        s.profile.assist = assist.clamp(0, 1);
        s.profile.quality = quality.clamp(0, 2);
        s.dirty = true;
    })
}
#[no_mangle]
pub extern "C" fn live_flush(p: &mut Profile) -> i32 {
    live(|s| {
        *p = s.profile;
        if !s.dirty {
            return 0;
        }
        if s.store.write(&s.profile).is_err() {
            return -1;
        }
        s.dirty = false;
        1
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    fn session() -> Session {
        let mut game: Game = unsafe { std::mem::zeroed() };
        reset(&mut game, 42, 0, 0, 0);
        let profile = Profile::default();
        let (store, _, _) = save::Store::load(&std::env::temp_dir().join("godbreak-test-no-files"));
        Session {
            game,
            profile,
            store,
            dirty: false,
            attempt_hits: 0,
            checkpoint: Box::new(Checkpoint {
                game,
                profile,
                attempt_hits: 0,
            }),
        }
    }
    #[test]
    fn reject_invalid_records() {
        let mut p = Profile::default();
        p.mastery[99] = b'1';
        assert_eq!(Profile::parse(&p.encode()), Some(p));
        for bad in [
            "GB1 1 1 1 11 1 1 0 1 0",
            "GB1 -1 1 1 0 1 1 0 1 0",
            "GB1 1 0 0 0 6 7 0 1 0 M1 101",
            "GB1 1 0 0 0 6 7 0 1 0 trailing",
            "GB1 1 0 0 0 6 7 0 1 0 M1",
        ] {
            assert!(Profile::parse(bad.as_bytes()).is_none());
        }
    }
    #[test]
    fn restore_view_and_session_without_false_reward() {
        let mut s = session();
        let mut view = s.game;
        let mut p = s.profile;
        view.god.hp = 0.;
        view.slayer = 3;
        view.stage = 999;
        p.shards = 500;
        assert!(s.reconcile(&mut view, &mut p));
        assert_eq!((view.stage, view.slayer, p.shards), (1, 0, 0));
        s.game.hero.hp = f32::NAN;
        s.game.gold = i32::MAX;
        s.profile.shards = 99999;
        assert!(s.reconcile(&mut view, &mut p));
        assert_eq!(
            (s.game.hero.hp, s.game.gold, s.profile.shards),
            (150., 115, 0)
        );
        assert!(!s.reconcile(&mut view, &mut p));
        assert!(!s.dirty);
        s.game.hero.hp = 1.;
        view.hero.hp = 1.;
        s.profile.shards = 500;
        p.shards = 500;
        assert!(s.reconcile(&mut view, &mut p));
        assert_eq!((view.hero.hp, p.shards), (150., 0));
    }
    #[test]
    fn forge_charges_exact_cost() {
        let mut p = Profile::default();
        assert!(!p.upgrade(1));
        p.shards = 56;
        for _ in 0..10 {
            assert!(p.upgrade(1));
        }
        assert!(!p.upgrade(1));
        assert!(!p.upgrade(3));
        assert_eq!((p.shards, p.level), (1, [0, 10, 0]));
    }
    #[test]
    fn guarded_run_awards_once() {
        let mut s = session();
        s.begin(42, 0, 0, 0);
        for n in [1, 1, 5] {
            action(&mut s.game, n);
        }
        for _ in 0..1800 {
            s.step(
                Input {
                    attack: 1,
                    spell: 1,
                    ult: 1,
                    aim: v(0., -9.),
                    movement: v(0., if s.game.hero.p.z > -5. { -1. } else { 0. }),
                    ..Input::default()
                },
                1. / 60.,
            );
            let mut view = s.game;
            let mut p = s.profile;
            s.commit();
            assert!(!s.reconcile(&mut view, &mut p));
            if s.game.phase == 3 {
                break;
            }
        }
        assert_eq!(s.game.phase, 3);
        for _ in 0..120 {
            s.step(Input::default(), 0.01);
        }
        assert_eq!((s.profile.shards, s.profile.best), (1, 1));
        assert!(s.dirty);
    }
    #[test]
    fn rehearsal_has_no_campaign_rewards() {
        let mut s = session();
        s.begin(42, 1, 1, 100);
        for _ in 0..400 {
            s.step(Input::default(), 0.01);
        }
        assert_eq!((s.profile.shards, s.profile.best), (0, 0));
    }
}
