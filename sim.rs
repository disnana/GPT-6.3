// GODBREAK combat simulation. All times in seconds, XZ in arena metres.
// C owns one plain-old-data snapshot. No pointers or allocations cross the ABI.
#[repr(C)]
#[derive(Copy, Clone, PartialEq, Default, Debug)]
pub struct V {
    x: f32,
    z: f32,
}
fn v(x: f32, z: f32) -> V {
    V { x, z }
}
impl V {
    fn dist(self, q: V) -> f32 {
        (self.x - q.x).hypot(self.z - q.z)
    }
    fn yaw(self, q: V) -> f32 {
        (q.x - self.x).atan2(q.z - self.z)
    }
    fn add(self, a: V, t: f32) -> V {
        v(self.x + a.x * t, self.z + a.z * t)
    }
    fn unit(self) -> V {
        let d = self.x.hypot(self.z).max(0.001);
        v(self.x / d, self.z / d)
    }
    fn bound(self) -> V {
        v(self.x.clamp(-12.6, 12.6), self.z.clamp(-8.6, 10.6))
    }
    fn towards(self, q: V) -> V {
        v(q.x - self.x, q.z - self.z).unit()
    }
}
#[repr(C)]
#[derive(Copy, Clone, PartialEq, Default)]
struct Unit {
    p: V,
    hp: f32,
    maxhp: f32,
    yaw: f32,
    hit: f32,
    swing: f32,
    cd: f32,
    slow: f32,
    kind: i32,
    tier: i32,
}
impl Unit {
    fn new(p: V, hp: f32, kind: i32) -> Self {
        Self {
            p,
            hp,
            maxhp: hp,
            kind,
            tier: 1,
            ..Self::default()
        }
    }
    fn tick(&mut self, dt: f32) {
        self.hit = (self.hit - dt * 5.).max(0.);
        self.swing = (self.swing - dt * 3.8).max(0.);
        self.cd -= dt;
        self.slow -= dt;
    }
    fn hurt(&mut self, d: f32) {
        self.hp = (self.hp - d).max(0.);
        self.hit = 1.;
    }
    fn heal(&mut self, d: f32) {
        self.hp = (self.hp + d).min(self.maxhp);
    }
}
#[repr(C)]
#[derive(Clone, Copy, PartialEq, Default)]
struct Effect {
    a: V,
    b: V,
    radius: f32,
    life: f32,
    duration: f32,
    kind: i32,
}
#[repr(C)]
#[derive(Clone, Copy, PartialEq)]
pub struct Game {
    hero: Unit,
    god: Unit,
    core: Unit,
    mob: [Unit; 48],
    tower: [Unit; 10],
    fx: [Effect; 160],
    time: f32,
    spawn: f32,
    warn: f32,
    cd: f32,
    dash: f32,
    inv: f32,
    blast: f32,
    mana: f32,
    death: f32,
    shake: f32,
    streak: f32,
    age: f32,
    stage: i32,
    gold: i32,
    kills: i32,
    combo: i32,
    phase: i32,
    selected: i32,
    offers: [i32; 3],
    relic: [i32; 12],
    reroll: i32,
    picks: i32,
    level: [i32; 3],
    events: i32,
    rng: u32,
    slot: i32,
    denied: i32,
    mirror: i32,
    road: i32,
    roads: [i32; 2],
    omen: i32,
    raid: i32,
    reward: f32,
    grace: f32,
    meteor: f32,
    discovery: f32,
    slayer: i32,
    judgment: i32,
    oath: i32,
    fulfilled: i32,
    kill_start: i32,
    counter: f32,
    blessing: f32,
    deck: [u8; 100],
    left: i32,
    last_spell: i32,
    practice: i32,
    spell: i32,
    timer: f32,
    span: f32,
    condition: i32,
    met: i32,
    hits: i32,
    anchor: V,
    source: V,
    title: [u8; 96],
    hint: [u8; 96],
}
#[repr(C)]
#[derive(Default, Copy, Clone)]
pub struct Input {
    movement: V,
    aim: V,
    attack: i32,
    spell: i32,
    dash: i32,
    ult: i32,
    build: i32,
    autoaim: i32,
    sanctuary: i32,
    smite: i32,
}
#[no_mangle]
pub extern "C" fn abi() -> i32 {
    std::mem::size_of::<Game>() as i32
}
#[no_mangle]
pub extern "C" fn reset(g: &mut Game, seed: i32, damage: i32, defense: i32, supply: i32) {
    *g = unsafe { std::mem::zeroed() };
    g.level = [damage, defense, supply];
    g.rng = (seed as u32) | 1;
    g.hero = Unit::new(v(0., 3.), 150. + 20. * defense as f32, 0);
    g.hero.yaw = std::f32::consts::PI;
    g.core = Unit::new(v(0., 8.), 300. + 40. * defense as f32, 0);
    g.gold = 115 + supply * 20;
    g.stage = 1;
    g.picks = 2;
    g.next();
}
impl Game {
    fn rand(&mut self, n: u32) -> i32 {
        self.rng ^= self.rng << 13;
        self.rng ^= self.rng >> 17;
        self.rng ^= self.rng << 5;
        (self.rng % n) as i32
    }
    fn emit(&mut self, n: i32) {
        self.events |= 1 << n;
    }
    fn fx(&mut self, k: i32, a: V, b: V, r: f32, t: f32) {
        // Hazard and healing lifetimes drive gameplay. Never overwrite them with particles.
        let idx = if matches!(k, 10 | 12 | 18 | 19 | 20 | 21 | 23 | 28..=33) {
            let Some(j) = self.fx[..72].iter().position(|f| f.life <= 0.) else {
                return;
            };
            j
        } else {
            self.slot = (self.slot + 1) % 87;
            73 + self.slot as usize
        };
        self.fx[idx] = Effect {
            a,
            b,
            radius: r,
            life: t,
            duration: t,
            kind: k,
        };
    }
    fn draft(&mut self) {
        self.phase = 1;
        for i in 0..3 {
            loop {
                let id = self.rand(12);
                if !self.offers[..i].contains(&id) {
                    self.offers[i] = id;
                    break;
                }
            }
        }
    }
    fn next(&mut self) {
        self.age = 0.;
        self.timer = 0.;
        self.condition = 0;
        self.fulfilled = 0;
        self.kill_start = self.kills;
        self.oath = (self.stage - 1) % 3;
        self.counter = 0.;
        self.blessing = 0.;
        self.reward = 0.;
        self.discovery = 0.;
        self.judgment = (self.slayer > 0) as i32;
        self.warn = 0.;
        self.omen = 0;
        self.meteor = 1.3;
        self.grace = 0.;
        self.blast = 0.;
        self.dash = 0.;
        self.inv = 0.;
        self.combo = 0;
        self.hero.cd = 0.;
        self.hero.p = v(0., 3.);
        self.death = 0.;
        self.spawn = 0.4;
        self.cd = 2.6;
        self.reroll = 1;
        self.mana = self.mana.max(35.);
        self.god = Unit::new(
            v(0., -9.),
            (700. + self.stage as f32 * 350.) * 1.13_f32.powi((self.stage - 1).min(40)),
            0,
        );
        if self.mirror != 0 {
            let hp = 1650.
                * (1. + 0.27 * (self.stage - 1) as f32)
                * 1.08_f32.powi((self.stage - 1).min(35));
            self.god = Unit::new(v(0., -9.), hp, 4);
        } else if self.stage % 4 == 0 {
            self.god.kind = 4;
        }
        if self.god.kind == 4 {
            self.cd = 0.8;
        }
        self.raid = if self.god.kind != 4 && self.rand(100) < 45 {
            1
        } else {
            0
        };
        if self.road == 6 {
            self.hero.heal(60.);
            self.core.heal(60.);
        }
        self.hero.slow = 0.;
        self.hero.heal(60.);
        self.core.heal(55.);
        self.fx.fill(Effect::default());
        self.mob.fill(Unit::default());
        self.draft();
    }
    fn r(&self, i: usize) -> f32 {
        self.relic[i] as f32
    }
    fn pair(&self, i: usize) -> bool {
        self.relic[i] > 0 && self.relic[i ^ 1] > 0
    }
    fn victory(&mut self) {
        self.timer = 0.;
        self.condition = 0;
        if self.raid == 3 {
            self.gold += 80;
            self.mana = (self.mana + 35.).min(100.);
            self.emit(17);
        }
        self.phase = 3;
        self.fx[..72].fill(Effect::default());
        self.fx(9, self.god.p, self.god.p, 7., 2.5);
        self.emit(10);
        self.shake = 1.;
    }
    // Reserve one effect slot for the time stop, even in a full arena.
    fn slice(&mut self, dt: f32) {
        let before = self.fx[72].life;
        self.fx[72].life -= dt;
        let left = self.fx[72].life;
        for (threshold, event) in [(5.46, 28), (3.5, 29), (1.61, 30)] {
            if before > threshold && left <= threshold {
                self.emit(event);
            }
        }
        if left > 0. {
            return;
        }
        self.fx[72] = Effect {
            kind: 34,
            duration: 1.7,
            life: 1.7,
            ..self.fx[72]
        };
        for j in 0..48 {
            if self.mob[j].hp > 0. {
                let p = self.mob[j].p;
                self.damage(j, self.mob[j].maxhp, false);
                self.fx(24, p, p, 1.5, 0.55);
            }
        }
        self.damage(48, self.god.maxhp, false);
        self.judgment = 0;
        self.mana = self.mana.min(100.);
        self.check_oath();
        self.emit(9);
        self.victory();
    }
    fn power(&self) -> f32 {
        1. + self.r(0) * 0.32 + self.level[0] as f32 * 0.12 + 0.035 * (self.stage - 1) as f32
    }
    fn damage(&mut self, i: usize, amount: f32, ice: bool) {
        if i == 48 {
            if self.god.hp <= 0. {
                return;
            }
            // Crossing half health calls a guard wave once. Towers can break the ward.
            let ward = self.slayer == 0 && self.mob.iter().any(|u| u.hp > 0. && u.tier == 2);
            let half = self.god.maxhp * 0.5;
            let before = self.god.hp;
            self.god.hurt(if ward { amount * 0.25 } else { amount });
            if before > half && self.god.hp <= half && self.god.hp > 0. {
                for side in [-1., 1.] {
                    if let Some(slot) = self.mob.iter_mut().find(|m| m.hp <= 0.) {
                        let p = v(side * 5., -5.8);
                        *slot = Unit::new(p, 45. + 12. * self.stage as f32, 3);
                        slot.tier = 2;
                        self.fx(11, p, p, 2., 0.7);
                    }
                }
                self.emit(8);
            }
            self.shake = self.shake.max(0.12);
        } else {
            let chilled = self.mob[i].slow > 0.;
            let d = if chilled && self.pair(4) {
                amount * 1.8
            } else {
                amount
            };
            let u = &mut self.mob[i];
            if u.hp <= 0. {
                return;
            }
            if ice {
                u.slow = 2.3;
            }
            u.hurt(d);
            if u.hp <= 0. {
                let pos = u.p;
                if u.kind == 9 {
                    self.gold += 80;
                    self.mana = (self.mana + 35.).min(100.);
                    self.reward = 3.;
                    self.emit(17);
                    self.fx(11, pos, pos, 3., 0.8);
                }
                self.fx(6, pos, pos, 1.3, 0.5);
                self.emit(6);
                self.kills += 1;
                self.gold += (7 + self.relic[6] * 3) * if self.road == 3 { 2 } else { 1 };
                self.mana += 3. + self.r(8) * 2.;
                self.hero.heal(self.r(2) * 2.5);
                if self.pair(2) {
                    self.core.heal(2.);
                }
            }
        }
    }
    fn aim(&self, p: V, range: f32) -> Option<usize> {
        let mut best = range;
        let mut result = None;
        for (i, u) in self.mob.iter().enumerate() {
            let d = p.dist(u.p);
            if u.hp > 0. && d < best {
                best = d;
                result = Some(i);
            }
        }
        if result.is_none() && p.dist(self.god.p) < range + 1.8 {
            Some(48)
        } else {
            result
        }
    }
    fn pos(&self, i: usize) -> V {
        if i == 48 {
            self.god.p
        } else {
            self.mob[i].p
        }
    }
    fn aoe(&mut self, p: V, r: f32, d: f32, ice: bool) {
        for i in 0..49 {
            if self.pos(i).dist(p) < r + if i == 48 { 1.6 } else { 0. } {
                self.damage(i, d, ice);
            }
        }
    }
    fn summon(&mut self) {
        let stage = self.stage;
        let n = (2 + stage / 2).min(8) + if self.road == 3 { 2 } else { 0 };
        for j in 0..n {
            let Some(i) = self.mob.iter().position(|u| u.hp <= 0.) else {
                break;
            };
            let x = (if j % 2 == 0 { 1. } else { -1. }) * (3.5 + self.rand(85) as f32 / 10.);
            let k = match self.rand(10) {
                0..=2 => 2,
                3..=4 if stage >= 2 => 3,
                _ => 1,
            };
            let hp = (28. + stage as f32 * 10.) * [0., 1., 0.7, 2.3][k as usize];
            self.mob[i] = Unit::new(v(x, -8.5), hp, k);
        }
    }
    fn strike(&mut self, p: V, r: f32, echo: bool) {
        let d = 16. + self.stage as f32 * 3.;
        if p.dist(self.hero.p) < r && self.inv <= 0. {
            self.hero.hurt(d * if self.road == 1 { 1.35 } else { 1. });
            if echo {
                self.hero.slow = 3.;
            }
            self.inv = 0.45;
            self.emit(7);
        }
        if p.dist(self.core.p) < r + 0.65 {
            self.core.hurt(d * 0.7);
            self.emit(7);
        }
        for u in &mut self.tower {
            if u.hp > 0. && u.p.dist(p) < r {
                u.hurt(d);
            }
        }
        self.shake = 0.7;
        self.fx(if echo { 13 } else { 7 }, p, p, r, 0.6);
        self.emit(9);
    }
    fn attacks(&mut self) {
        let wave = self.stage.min(9);
        self.cd = (3.25 - 0.16 * wave as f32).max(1.6);
        let k = (self.god.tier + self.stage) % 4;
        self.god.tier += 1;
        let p = self.hero.p;
        self.emit(8);
        self.warn = 1.45;
        self.omen = 0;
        let radius = 2.45 + 0.09 * wave as f32;
        if self.god.kind == 4 {
            // Lock both positions now. Crossing the centre later cannot retarget the echo.
            self.cd = (3.1 - 0.05 * wave as f32).max(2.7);
            if self.practice > 0 || (self.god.tier - 1) % 6 != 0 {
                self.cast(self.god.p);
                self.warn = self.timer;
                self.cd = self.cd.max(self.timer + 0.18);
                return;
            }
            self.warn = 2.;
            let pattern = ((self.god.tier - 1) / 6 - 1 + self.stage - 1) % 3;
            self.omen = 4 + pattern;
            if pattern == 1 {
                // A broken clock face: the gap rotates each cast.
                let gap = self.rand(8);
                for j in 0..8 {
                    if j == gap {
                        continue;
                    }
                    let a = j as f32 * std::f32::consts::FRAC_PI_4;
                    let q = p.add(v(a.cos(), a.sin()), 4.2).bound();
                    self.fx(12, q, q, 1.62, 1.75);
                }
                self.fx(10, p, p, 2.5, 2.);
                return;
            } else if pattern == 2 {
                for j in -3..=3 {
                    let q = v(j as f32 * 3.55, p.z);
                    self.fx(12, q, q, 2., 1.10 + (3 - j) as f32 * 0.15);
                }
                return;
            }
            self.fx(10, p, p, radius, 1.15);
            self.fx(12, v(-p.x, p.z), p, radius + 0.6, 2.);
            if self.god.hp <= self.god.maxhp * 0.5 {
                for side in [-1., 1.] {
                    let q = v(side * 6., (p.z + 4.).min(9.));
                    self.fx(12, q, q, 2., 2.);
                }
            }
            return;
        }
        if self.god.tier % 2 == 0 {
            self.omen = (self.stage - 1) % 3 + 1;
            self.emit(23);
            match self.omen {
                1 => {
                    // A fissure leaves persistent fire after each impact.
                    for j in -2..=2 {
                        let q = v(p.x + j as f32 * 3.8, p.z);
                        if q.x.abs() < 14. {
                            self.fx(21, q, q, 1.95, 1.45);
                        }
                    }
                }
                2 => {
                    // Eyes steal charge only when the player fails to dodge.
                    self.fx(18, p, p, 3.1, 1.45);
                    for side in [-1., 1.] {
                        let q = v(-p.x, p.z + side * 4.).bound();
                        self.fx(18, q, q, 2.3, 1.75);
                    }
                }
                _ => {
                    // Stars collapse from the edge inward.
                    for j in 0..9 {
                        let a = j as f32 * 1.22;
                        let q = p.add(v(a.cos(), a.sin()), 7. - 0.86 * j as f32).bound();
                        self.fx(10, q, q, 1.8, 0.95 + j as f32 * 0.14);
                    }
                }
            }
            return;
        }
        self.fx(10, p, p, radius, 1.45);
        match k {
            0 => {
                for i in -2..=2 {
                    let q = v(i as f32 * 5., p.z);
                    if p.dist(q) > 2. {
                        self.fx(10, q, q, 2.2, 1.6);
                    }
                }
            }
            1 => {
                for u in self.tower {
                    if u.hp > 0. {
                        self.fx(10, u.p, u.p, 1.8, 1.8);
                    }
                }
            }
            2 => {
                for i in 0..5 {
                    let a = i as f32 * 1.257;
                    let q = p.add(v(a.cos(), a.sin()), 4.5).bound();
                    self.fx(10, q, q, 1.55, 1.95);
                }
            }
            _ => {
                for i in 0..5 {
                    let q = v(p.x, -7. + i as f32 * 3.75);
                    self.fx(10, q, q, 1.75, 1.2 + i as f32 * 0.18);
                }
            }
        }
    }
    fn build(&mut self, p: V) {
        let fee = cost(self, p);
        if fee < 0 || fee > self.gold {
            self.denied = if fee < 0 { 1 } else { 2 };
            self.emit(0);
            return;
        }
        let mut cell = None;
        for (i, u) in self.tower.iter().enumerate() {
            if u.hp > 0. && u.p.dist(p) < 1.55 {
                cell = Some(i);
            }
        }
        let i = cell.unwrap_or_else(|| self.tower.iter().position(|u| u.hp <= 0.).unwrap());
        let mut q = p;
        if let Some(j) = cell {
            self.tower[j].tier += 1;
            q = self.tower[j].p;
        } else {
            self.tower[i] = Unit::new(q, 100., 4 + self.selected);
        }
        self.tower[i].maxhp = 90. + self.tower[i].tier as f32 * 45.;
        self.tower[i].hp = self.tower[i].maxhp;
        self.gold -= fee;
        self.fx(11, q, q, 1.7, 0.7);
        self.emit(13);
    }
    fn towers(&mut self, dt: f32) {
        for j in 0..10 {
            self.tower[j].tick(dt);
            let u = self.tower[j];
            if u.hp <= 0. || u.cd > 0. {
                continue;
            }
            let Some(i) = self.aim(u.p, 8. + u.tier as f32 * 0.7) else {
                continue;
            };
            let p = self.pos(i);
            let scale = (if self.road == 4 { 1.6 } else { 1. })
                * (1. + self.r(7) * 0.45)
                * (if self.pair(6) { 1.5 } else { 1. })
                * (1. + (u.tier - 1) as f32 * 0.75);
            let d = [26., 14., 17.][(u.kind - 4) as usize] * scale;
            self.tower[j].cd = [0.85, 1.1, 1.35][(u.kind - 4) as usize];
            self.tower[j].swing = 1.;
            self.tower[j].yaw = u.p.yaw(p);
            self.fx(u.kind - 1, u.p, p, 1.9, 0.32);
            self.emit(5);
            if u.kind == 5 {
                self.aoe(p, 2.6, d, true);
            } else {
                self.damage(i, d, false);
                if u.kind == 6 {
                    let mut hits = 0;
                    for n in 0..48 {
                        let b = self.mob[n];
                        if i != n && b.hp > 0. && p.dist(b.p) < 5. {
                            self.fx(5, p, b.p, 0., 0.3);
                            self.damage(n, d, false);
                            hits += 1;
                            if hits == 3 {
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
    // Sample the origin, before movement or impact. Overlapping circles count once.
    fn can_counter(&self) -> bool {
        self.phase == 0
            && self.dash <= 0.
            && self.god.hp > 0.
            && self.fx[..72].iter().any(|e| {
                matches!(e.kind, 10 | 12 | 18 | 21 | 32 | 33)
                    && e.life > 0.
                    && e.life <= 0.24
                    && self.hero.p.dist(e.a) < e.radius
            })
    }
    fn check_oath(&mut self) {
        if self.fulfilled != 0 {
            return;
        }
        match self.oath {
            0 if self.counter > 0. => self.mana = 100.,
            1 if self.combo >= 10 => self.gold += 60,
            2 if self.kills - self.kill_start >= 6 => {
                self.core.heal(50.);
                self.hero.heal(50.);
                for u in &mut self.tower {
                    if u.hp > 0. {
                        u.heal(50.);
                    }
                }
            }
            _ => return,
        }
        self.fulfilled = 1;
        self.blessing = 2.2;
        self.fx(11, self.hero.p, self.hero.p, 2., 0.65);
        self.emit(26);
    }
    fn player(&mut self, i: Input, dt: f32) {
        let p = self.hero.p;
        let dir = i.movement.unit();
        self.hero.p = p
            .add(dir, dt * if self.hero.slow > 0. { 4.8 } else { 8. })
            .bound();
        let mut q = i.aim;
        let active = self.phase == 0;
        let (reach, delay, base, effect, sound) = match self.hero.kind {
            7 => (3.65, 0.18, 26., 14, 18),
            8 => (11., 0.46, 46., 15, 19),
            _ => (4.8, 0.32, 39., 0, 2),
        };
        let target = if i.autoaim != 0 && active {
            self.aim(self.hero.p, reach)
        } else {
            None
        };
        if let Some(n) = target {
            q = self.pos(n);
        }
        self.hero.yaw = self.hero.p.yaw(q);
        if i.dash != 0 && self.dash <= 0. {
            let aim = if dir.x == 0. && dir.z == 0. {
                p.towards(q)
            } else {
                dir
            };
            self.hero.p = p.add(aim, 4.6).bound();
            self.dash = (if self.road == 2 { 3.2 } else { 2. }) / (1. + 0.3 * self.r(11));
            self.hero.slow = 0.;
            self.inv = 0.38;
            self.fx(8, p, self.hero.p, 1., 0.33);
            self.emit(14);
            if active && self.pair(10) {
                self.hero.heal(8.);
            }
            if active && self.r(10) > 0. {
                self.aoe(self.hero.p, 3.5, 60. * self.r(10) * self.power(), false);
            }
        }
        if i.build != 0 {
            self.build(i.aim);
        }
        if !active {
            return;
        }
        let p = self.hero.p;
        let power = self.power();
        if i.sanctuary != 0 && self.grace <= 0. {
            self.grace = 12.;
            self.fx(20, p, p, 4.6, 4.);
            self.emit(22);
        }
        if (i.attack != 0 || target.is_some()) && self.hero.cd <= 0. {
            self.hero.cd = delay / (1. + 0.25 * self.r(1));
            self.hero.swing = 1.;
            let f = p.towards(q);
            self.fx(effect, p, p.add(f, reach), reach, delay.min(0.28));
            self.emit(sound);
            let mut hit = false;
            let d = power
                * base
                * if self.road == 1 { 1.6 } else { 1. }
                * if self.pair(0) && self.combo % 3 == 2 {
                    2.
                } else {
                    1.
                };
            for n in 0..49 {
                let b = self.pos(n);
                if (n < 48 && self.mob[n].hp <= 0.)
                    || p.dist(b) >= reach + if n == 48 { 1.8 } else { 0. }
                {
                    continue;
                }
                let u = p.towards(b);
                let dot = f.x * u.x + f.z * u.z;
                if self.hero.kind == 8 {
                    let width = if n == 48 { 2. } else { 0.95 };
                    if dot < 0. || ((b.x - p.x) * f.z - (b.z - p.z) * f.x).abs() > width {
                        continue;
                    }
                } else if dot < 0.12 && p.dist(b) > 1.5 {
                    continue;
                }
                self.damage(n, d, false);
                self.fx(1, b, b, 1., 0.25);
                if !hit && self.relic[5] > 0 {
                    let j = self
                        .mob
                        .iter()
                        .position(|m| m.hp > 0. && m.p.dist(b) < 6. && m.p.dist(b) > 0.01)
                        .unwrap_or(n);
                    self.fx(5, b, self.pos(j), 1., 0.3);
                    self.damage(j, 20. * self.r(5) * power, false);
                }
                hit = true;
            }
            if hit {
                self.combo += 1;
                self.streak = 2.;
                self.emit(3);
                self.mana += match self.hero.kind {
                    7 => 2.8,
                    8 => 6.,
                    _ => 4.,
                };
            }
        }
        if i.spell != 0 && self.blast <= 0. {
            let r = 3.4 + self.r(4);
            let b = i.aim.bound();
            self.blast = if self.road == 4 { 4.5 } else { 3. };
            match self.hero.kind {
                7 => {
                    let end = p.add(p.towards(b), p.dist(b).min(6.)).bound();
                    self.hero.p = end;
                    self.inv = self.inv.max(0.32);
                    self.aoe(end, r, 108. * power, self.r(4) > 0.);
                    self.fx(8, p, end, 1., 0.32);
                    self.fx(16, end, end, r, 0.54);
                    self.emit(20);
                }
                8 => {
                    self.aoe(b, r + 1., 76. * power, true);
                    self.fx(15, p, b, 1., 0.35);
                    self.fx(17, b, b, r + 1., 0.6);
                    self.emit(19);
                }
                _ => {
                    self.aoe(b, r, 91. * power, self.r(4) > 0.);
                    self.fx(3, p, b, 1., 0.28);
                    self.fx(2, b, b, r, 0.53);
                    self.emit(4);
                }
            }
        }
        if i.ult != 0 && self.mana >= 100. {
            let r = if self.pair(8) { 18. } else { 9. };
            self.mana = 0.;
            self.inv = 0.75;
            self.shake = 0.8;
            let (center, dmg, k, sound) = match self.hero.kind {
                7 => (self.hero.p, 335., 16, 20),
                8 => (i.aim.bound(), 260., 17, 21),
                _ => (self.hero.p, 280., 2, 9),
            };
            self.aoe(
                center,
                r,
                (dmg + 100. * self.r(9)) * power,
                self.hero.kind == 8,
            );
            self.fx(k, center, center, r, 0.9);
            self.emit(sound);
        }
        self.mana = self.mana.min(100.);
    }
    fn enemies(&mut self, dt: f32) {
        for j in 0..48 {
            let mut u = self.mob[j];
            if u.hp <= 0. {
                continue;
            }
            u.tick(dt);
            if u.kind == 9 {
                if u.cd <= 0. {
                    self.cast(u.p);
                    u.swing = 1.;
                    u.cd = 4.2;
                    self.emit(8);
                }
                self.mob[j] = u;
                continue;
            }
            let mut target = usize::MAX;
            let mut p = self.core.p;
            if u.p.dist(self.hero.p) < 2.8 {
                target = 10;
                p = self.hero.p;
            } else if let Some(i) = self
                .tower
                .iter()
                .position(|b| b.hp > 0. && b.p.dist(u.p) < 2.1)
            {
                target = i;
                p = self.tower[i].p;
            }
            u.yaw = u.p.yaw(p);
            if u.p.dist(p) > 1.3 {
                let speed =
                    [0., 2.3, 3.9, 1.7][u.kind as usize] * if u.slow > 0. { 0.3 } else { 1. };
                u.p = u.p.add(
                    u.p.towards(p),
                    dt * speed * if self.road == 2 { 0.65 } else { 1. },
                );
            } else if u.cd <= 0. {
                u.swing = 1.;
                u.cd = 0.96;
                let d = (8. + self.stage as f32 * 1.5) * if u.kind == 3 { 2. } else { 1. };
                if target == 10 {
                    if self.inv <= 0. {
                        self.hero.hurt(d * if self.road == 1 { 1.35 } else { 1. });
                        self.inv = 0.35;
                        self.emit(7);
                    }
                } else if target < 10 {
                    self.tower[target].hurt(d);
                } else {
                    self.core.hurt(d);
                    self.emit(7);
                }
            }
            self.mob[j] = u;
        }
    }
    fn junction(&mut self) {
        self.phase = 7;
        let mut ids = [1, 2, 3, 4, 5, 6];
        for i in 0..2 {
            let j = i + self.rand((6 - i) as u32) as usize;
            ids.swap(i, j);
        }
        self.roads = [ids[0], ids[1]];
        if self.roads.contains(&self.road) {
            let i = if self.roads[0] == self.road { 0 } else { 1 };
            self.roads[i] = ids[2];
        }
    }
    fn encounter(&mut self, dt: f32) {
        self.reward = (self.reward - dt).max(0.);
        if self.raid == 1 && self.age >= 3. && self.god.hp > 0. {
            // One drop roll on arrival, independent of which type of encounter follows.
            let drop = self.rand(100) < 99;
            self.emit(16);
            if self.rand(2) == 0 {
                // The intruder takes the throne. The original boss awards no kill,
                // and its pending strikes cannot resolve during the transition.
                self.raid = 3;
                self.phase = 8;
                self.death = 0.;
                self.god.hp = 0.;
                self.warn = 0.;
                self.mob.fill(Unit::default());
                for e in &mut self.fx {
                    if e.kind != 20 {
                        *e = Effect::default();
                    }
                }
                self.fx(13, self.god.p, self.god.p, 4., 0.8);
                self.fx(9, self.god.p, self.god.p, 6., 1.65);
                self.emit(10);
                self.shake = 0.72;
            } else {
                self.raid = 2;
                let p = v(if self.hero.p.x > 0. { -7. } else { 7. }, -4.);
                let mut u = Unit::new(p, 105. + self.stage as f32 * 24., 9);
                u.cd = 0.45;
                // At three seconds the only existing enemies are the opening waves.
                if let Some(slot) = self.mob.iter_mut().find(|u| u.hp <= 0.) {
                    *slot = u;
                }
                self.fx(11, p, p, 3., 0.75);
            }
            if drop {
                if self.slayer > 0 {
                    self.hero.heal(self.hero.maxhp);
                    self.core.heal(self.core.maxhp);
                    self.mana = 100.;
                }
                self.slayer = (self.slayer + 1).min(3);
                self.judgment = 1;
                self.discovery = 4.;
                if self.raid == 2 {
                    self.fx(23, self.hero.p, self.hero.p, 2., 1.6);
                    self.emit(15);
                }
            }
        }
        if self.phase == 0 && self.road == 5 {
            self.mana = (self.mana + 4. * dt).min(100.);
            self.meteor -= dt;
            if self.meteor <= 0. {
                self.meteor = 2.5;
                let p = v(self.rand(23) as f32 - 11., self.rand(17) as f32 - 7.);
                self.fx(10, p, p, 2.9, 1.5);
            }
        }
    }
    fn advance(&mut self) {
        self.stage += 1;
        self.picks = 1;
        self.gold += 75;
        self.next();
    }
}
#[no_mangle]
pub extern "C" fn action(g: &mut Game, key: i32) {
    if g.judgment == -1 {
        if key == 5 {
            g.fx[72].life = 0.;
        }
        return;
    }
    match (g.phase, key) {
        (1, 7) if g.stage == 1 && g.picks == 2 => {
            g.mirror = 1;
            g.cd = 0.8;
            g.raid = 0;
            g.god = Unit::new(v(0., -9.), 1650., 4);
            g.gold = 145 + 20 * g.level[2];
        }
        (1, 1..=3) => {
            let id = g.offers[(key - 1) as usize] as usize;
            g.relic[id] += 1;
            if id == 3 {
                for u in [&mut g.hero, &mut g.core] {
                    u.maxhp += 50.;
                    u.heal(50.);
                }
            }
            g.emit(15);
            g.picks -= 1;
            if g.picks == 0 {
                g.phase = 2;
            } else {
                g.draft();
            }
        }
        (1, 4) if g.reroll > 0 => {
            g.reroll -= 1;
            g.draft();
            g.emit(1);
        }
        (0 | 2, 1..=3) => {
            g.selected = key - 1;
            g.emit(1);
        }
        (2, 12) => {
            // Change only base HP. Preserve the current health fraction and all relic bonuses.
            let (kind, delta) = match g.hero.kind {
                0 => (7, -15.),
                7 => (8, -15.),
                _ => (0, 30.),
            };
            let fraction = g.hero.hp / g.hero.maxhp;
            g.hero.kind = kind;
            g.hero.maxhp += delta;
            g.hero.hp = g.hero.maxhp * fraction;
            g.emit(1);
        }
        (2, 11) => {
            g.oath = (g.oath + 1) % 3;
            g.emit(1);
        }
        (2, 5) => {
            g.phase = 0;
            g.emit(1);
        }
        (5 | 6, 6) => g.junction(),
        (7, 1..=2) => {
            g.road = g.roads[(key - 1) as usize];
            g.advance();
            g.emit(24);
        }
        (1, 8..=10) if g.stage == 1 && g.picks == 2 => {
            g.hero.kind = [0, 7, 8][(key - 8) as usize];
            g.hero.maxhp = [150., 135., 120.][(key - 8) as usize] + 20. * g.level[1] as f32;
            g.hero.hp = g.hero.maxhp;
        }
        _ => {}
    }
}
#[no_mangle]
pub extern "C" fn counter_ready(g: &Game) -> i32 {
    g.can_counter() as i32
}
#[no_mangle]
pub extern "C" fn cost(g: &Game, p: V) -> i32 {
    if g.road == 6 {
        return -1;
    }
    for u in g.tower {
        if u.hp > 0. && u.p.dist(p) < 1.55 {
            return if u.tier < 3 { 25 + 20 * u.tier } else { -1 };
        }
    }
    if p.x.abs() > 12.2
        || p.z < -6.
        || p.z > 10.
        || p.dist(g.core.p) < 2.
        || g.tower.iter().all(|u| u.hp > 0.)
    {
        return -1;
    }
    [40, 45, 55][g.selected as usize]
}
#[no_mangle]
pub extern "C" fn simulate(g: &mut Game, i: Input, dt: f32) {
    if g.practice > 0 {
        g.hero.hp = g.hero.maxhp;
        g.core.hp = g.core.maxhp;
        g.god.hp = g.god.maxhp;
        g.spawn = 99.;
    }
    if g.phase == 8 {
        g.death += dt;
        g.shake = (g.shake - 2. * dt).max(0.);
        for e in &mut g.fx {
            if e.kind == 20 {
                continue;
            }
            e.life = (e.life - dt).max(0.);
        }
        if g.death >= 1.8 {
            g.god = Unit::new(v(0., -9.), g.god.maxhp * 1.1, 4);
            g.death = 0.;
            g.phase = 0;
            g.cd = 0.8;
            g.spawn = 1.2;
            g.omen = 0;
            g.inv = 0.7;
            if g.discovery > 0. {
                g.fx(23, g.hero.p, g.hero.p, 2., 1.6);
                g.emit(15);
            }
        }
        return;
    }
    if !matches!(g.phase, 0 | 2 | 3) {
        return;
    }
    if g.phase == 0 && g.slayer > 0 && g.practice == 0 {
        if i.smite != 0 && g.judgment == 1 {
            g.judgment = -1;
            g.fx.fill(Effect::default());
            g.shake = 0.;
            g.condition = 0;
            g.hero.yaw = g.hero.p.yaw(g.god.p);
            g.fx[72] = Effect {
                kind: 22,
                a: g.hero.p,
                b: g.god.p,
                radius: 7.,
                duration: 7.,
                life: 7.,
            };
            g.emit(27);
        }
        if g.judgment == -1 {
            g.slice(dt);
            return;
        }
    }
    g.time += dt;
    g.counter = (g.counter - dt).max(0.);
    g.blessing = (g.blessing - dt).max(0.);
    g.shake = (g.shake - dt * 2.).max(0.);
    g.hero.tick(dt);
    g.god.tick(dt);
    g.core.tick(dt);
    g.discovery = (g.discovery - dt).max(0.);
    g.grace = (g.grace - dt).max(0.);
    g.blast = (g.blast - dt).max(0.);
    g.dash = (g.dash - dt).max(0.);
    g.inv -= dt;
    g.streak -= dt;
    if g.streak <= 0. {
        g.combo = 0;
    }
    g.warn = (g.warn - dt).max(0.);
    if g.phase == 0 && g.timer > 0. && g.condition != 0 {
        g.update_condition(i);
        if g.timer <= dt {
            if g.met != 0 {
                g.solve(g.hero.p);
            } else {
                g.penalty();
            }
            g.condition = 0;
        }
    }
    g.timer = (g.timer - dt).max(0.);
    if g.phase == 0 && g.timer > 0. && (i.dash != 0 || i.attack != 0 || i.spell != 0) {
        g.ritual_input(i);
    }
    if i.dash != 0 && g.can_counter() {
        g.inv = g.inv.max(0.38);
        g.blast = 0.;
        g.counter = 1.15;
        g.mana = (g.mana + 20.).min(100.);
        g.fx(24, g.hero.p, g.god.p, 2., 0.65);
        g.damage(48, g.god.maxhp * 0.055, false);
        g.emit(25);
    }
    for j in 0..160 {
        let e = &mut g.fx[j];
        if e.life <= 0. {
            continue;
        }
        let previous_life = e.life;
        let span = e.life.min(dt);
        e.life -= dt;
        let expired = e.life <= 0.;
        if matches!(e.kind, 31 | 32) {
            e.a =
                e.a.add(e.a.towards(e.b), e.a.dist(e.b) * span / previous_life);
        } else if e.kind == 33 && previous_life > 0.6 {
            e.a =
                e.a.add(e.a.towards(g.hero.p), (3. * span).min(e.a.dist(g.hero.p)));
            e.b = e.a;
        }
        let armed = e.duration - e.life >= 0.5;
        let (p, r, k) = (e.a, e.radius, e.kind);
        if g.phase != 0 {
            continue;
        }
        if expired && matches!(k, 28..=30) {
            if k == 28 && g.hero.p.dist(p) <= r {
                g.solve(p);
            } else {
                g.penalty();
            }
        }
        if k == 31 && armed && g.hero.p.dist(p) < r && g.inv <= 0. {
            g.hero.hurt(10. + g.stage as f32);
            g.inv = 0.55;
            g.emit(7);
        }
        if k == 20 {
            if g.hero.hp > 0. && g.hero.p.dist(p) < r {
                g.hero.heal(9. * span);
            }
            if g.core.hp > 0. && g.core.p.dist(p) < r {
                g.core.heal(8. * span);
            }
            for u in &mut g.tower {
                if u.hp > 0. && u.p.dist(p) < r {
                    u.heal(12. * span);
                }
            }
        }
        if k == 19 && g.hero.p.dist(p) < r && g.inv <= 0. {
            g.hero.hurt(if g.road == 1 { 10.8 } else { 8. });
            g.inv = 0.55;
            g.emit(7);
        }
        if expired && matches!(k, 10 | 12 | 18 | 21 | 32 | 33) {
            if k == 18 && g.hero.p.dist(p) < r && g.inv <= 0. {
                g.mana = (g.mana - 22.).max(0.);
            }
            g.strike(p, r, k == 12);
            if k == 21 {
                g.fx(19, p, p, r, 2.4);
            }
        }
    }
    if g.phase == 3 {
        g.death += dt;
        if g.death >= 2.5 {
            if g.mirror != 0 && g.stage == 1 {
                g.phase = 6;
                g.emit(11);
            } else if g.mirror != 0 || g.stage > 3 {
                g.junction();
            } else if g.stage == 3 {
                g.phase = 5;
                g.emit(11);
            } else {
                g.advance();
            }
        }
        return;
    }
    if g.hero.hp > 0. && g.core.hp > 0. {
        g.player(i, dt);
        if g.phase == 2 {
            return;
        }
        g.age += dt;
        g.encounter(dt);
        if g.phase == 8 {
            g.timer = 0.;
            g.condition = 0;
            return;
        }
        g.cd -= dt;
        g.spawn -= dt;
        if g.spawn <= 0. {
            g.summon();
            g.spawn = (3.7 - 0.15 * g.stage as f32).max(1.5);
        }
        if g.cd <= 0. {
            g.attacks();
        }
        g.towers(dt);
        if g.practice != 0 {
            if g.hero.hp < g.hero.maxhp {
                g.hits += 1;
            }
            g.god.hp = g.god.maxhp;
        } else {
            g.check_oath();
        }
        if g.god.hp <= 0. {
            g.victory();
            return;
        }
        g.enemies(dt);
    }
    if g.hero.hp <= 0. || g.core.hp <= 0. {
        g.phase = 4;
        g.emit(12);
    }
}
include!("mirror_spells.rs");
#[cfg(test)]
mod tests {
    use super::*;
    fn start() -> Game {
        let mut g: Game = unsafe { std::mem::zeroed() };
        reset(&mut g, 42, 0, 0, 0);
        g
    }
    #[test]
    fn draft() {
        let mut g = start();
        for _ in 0..500 {
            g.draft();
            let [a, b, c] = g.offers;
            assert!(a != b && b != c && a != c);
        }
        action(&mut g, 4);
        let offers = g.offers;
        action(&mut g, 4);
        assert_eq!(g.offers, offers);
        for id in [2, 3] {
            g.offers[0] = id;
            action(&mut g, 1);
        }
        assert!(g.pair(2));
        assert_eq!(g.phase, 2);
        assert_eq!(g.core.hp, 350.);
    }
    #[test]
    fn tower() {
        let mut g = start();
        let p = v(1., 2.);
        g.build(p);
        assert_eq!(g.gold, 75);
        g.build(p);
        g.build(p);
        assert_eq!(g.gold, 30);
        assert_eq!(g.tower[0].tier, 2);
        assert_eq!(cost(&g, g.core.p), -1);
    }
    #[test]
    fn idle_defeat() {
        let mut g = start();
        g.phase = 0;
        for _ in 0..6000 {
            simulate(&mut g, Input::default(), 0.016);
        }
        assert_eq!(g.phase, 4);
    }
    #[test]
    fn campaign() {
        let mut g = start();
        for stage in 1..=3 {
            g.phase = 0;
            g.hero.p = v(0., -6.);
            g.gold = 500;
            for x in [-5., 5.] {
                if cost(&g, v(x, 0.)) > 0 {
                    g.build(v(x, 0.));
                }
            }
            let hp = g.god.maxhp;
            for _ in 0..2000 {
                simulate(
                    &mut g,
                    Input {
                        attack: 1,
                        spell: 1,
                        ult: 1,
                        aim: v(0., -9.),
                        ..Input::default()
                    },
                    0.016,
                );
            }
            if stage == 3 {
                assert_eq!(g.phase, 5);
                action(&mut g, 6);
                assert_eq!(g.phase, 7);
                action(&mut g, 1);
            }
            assert_eq!(g.phase, 1);
            assert!(g.god.maxhp > hp);
        }
    }
    #[test]
    fn ward() {
        let mut g = start();
        g.damage(48, 600., false);
        let hp = g.god.hp;
        g.damage(48, 100., false);
        assert_eq!(g.god.hp, hp - 25.);
        g.damage(0, 500., false);
        g.damage(1, 500., false);
        g.damage(48, 100., false);
        assert_eq!(g.god.hp, hp - 125.);
    }
    #[test]
    fn mirror_echo() {
        let mut g = start();
        action(&mut g, 7);
        assert_eq!(g.god.kind, 4);
        g.hero.p = v(6., 1.);
        g.phase = 0;
        g.god.tier = 6;
        g.attacks();
        assert_eq!(g.fx[1].a.x, -6.);
        assert!(g.fx[0].life < g.fx[1].life);
        for _ in 0..220 {
            g.fx(1, v(1., 1.), v(1., 1.), 1., 0.3);
        }
        g.hero.p = v(-6., 1.);
        for _ in 0..190 {
            simulate(&mut g, Input::default(), 0.01);
        }
        assert!(g.hero.slow <= 0.);
        assert_eq!(g.hero.hp, g.hero.maxhp);
        for _ in 0..15 {
            simulate(&mut g, Input::default(), 0.01);
        }
        assert!(g.hero.slow > 2.9);
        simulate(
            &mut g,
            Input {
                dash: 1,
                ..Input::default()
            },
            0.01,
        );
        assert!(g.hero.slow <= 0.);
        let hp = g.hero.hp;
        let p = g.hero.p;
        g.strike(p, 3., true);
        assert_eq!(hp, g.hero.hp);
        assert!(g.hero.slow <= 0.);
    }
    #[test]
    fn mirror_duel_and_endless() {
        let mut g = start();
        action(&mut g, 7);
        action(&mut g, 1);
        action(&mut g, 1);
        for x in [-5., 5.] {
            g.build(v(x, -2.));
        }
        action(&mut g, 5);
        g.hero.p = v(3., -5.);
        for _ in 0..2000 {
            simulate(
                &mut g,
                Input {
                    attack: 1,
                    spell: 1,
                    ult: 1,
                    aim: v(0., -9.),
                    ..Input::default()
                },
                0.016,
            );
        }
        assert_eq!(g.phase, 6);
        assert_eq!(g.stage, 1);
        action(&mut g, 6);
        assert_eq!(g.phase, 7);
        action(&mut g, 1);
        assert_eq!((g.stage, g.god.kind, g.mirror), (2, 4, 1));
        g.mirror = 0;
        g.stage = 3;
        g.phase = 5;
        action(&mut g, 6);
        action(&mut g, 1);
        assert_eq!(g.god.kind, 4);
        assert!(g.god.hp > 1650.);
        g.advance();
        assert_ne!(g.god.kind, 4);
    }
    #[test]
    fn core_loss() {
        let mut g = start();
        g.phase = 0;
        g.core.hp = 1.;
        g.mob[0] = Unit::new(g.core.p, 30., 1);
        simulate(&mut g, Input::default(), 0.016);
        assert_eq!(g.phase, 4);
    }

    fn arrive(seed: u32) -> Game {
        let mut g = start();
        g.phase = 0;
        g.age = 3.;
        g.raid = 1;
        g.rng = seed;
        g.encounter(0.01);
        g
    }
    #[test]
    fn usurpation_only_rewards_the_final_kill() {
        let mut g = arrive(10);
        assert_eq!((g.phase, g.raid, g.slayer, g.god.hp), (8, 3, 1, 0.));
        assert_eq!((g.gold, g.kills), (115, 0));
        for _ in 0..179 {
            simulate(
                &mut g,
                Input {
                    smite: 1,
                    attack: 1,
                    ..Input::default()
                },
                0.01,
            );
        }
        assert_eq!((g.phase, g.judgment, g.age), (8, 1, 3.));
        for _ in 0..2 {
            simulate(&mut g, Input::default(), 0.01);
        }
        assert_eq!((g.phase, g.god.kind, g.god.hp, g.mirror), (0, 4, 1155., 0));
        g.damage(48, 99999., false);
        simulate(&mut g, Input::default(), 0.01);
        assert_eq!((g.phase, g.gold), (3, 195));
        for _ in 0..260 {
            simulate(&mut g, Input::default(), 0.01);
        }
        assert_eq!((g.stage, g.phase, g.gold, g.mirror), (2, 1, 270, 0));
    }
    #[test]
    fn arrival_rolls_once_in_both_variants() {
        for (seed, raid, drop) in [(56, 2, 0), (289, 3, 0), (5, 2, 1), (10, 3, 1)] {
            let mut g = arrive(seed);
            g.encounter(0.01);
            assert_eq!((g.raid, g.slayer, g.judgment), (raid, drop, drop));
            if raid == 2 {
                assert_eq!(g.mob.iter().filter(|u| u.kind == 9).count(), 1);
                assert_eq!(g.god.hp, 1050.);
                g.damage(0, 9999., false);
                g.damage(0, 9999., false);
                assert_eq!((g.gold, g.kills), (202, 1));
            }
        }
    }
    #[test]
    fn judgment_bypasses_ward_once_and_recharges() {
        let mut g = arrive(5);
        g.spawn = 100.;
        g.cd = 100.;
        g.mob[0].tier = 2;
        for tick in 0..740 {
            simulate(
                &mut g,
                Input {
                    smite: 1,
                    ..Input::default()
                },
                0.01,
            );
            if tick == 690 {
                assert_eq!(g.age, 3.);
                assert_eq!(g.god.hp, 1050.);
            }
        }
        assert_eq!((g.god.hp, g.judgment), (0., 0));
        assert_eq!((g.phase, g.kills, g.gold), (3, 1, 202));
        assert!(g.mob.iter().all(|u| u.hp <= 0.));
        g.advance();
        assert_eq!((g.slayer, g.judgment), (1, 1));
    }
    #[test]
    fn mirror_routes_keep_the_duel_and_rotate() {
        let mut g = start();
        action(&mut g, 7);
        for _ in 0..30 {
            g.junction();
            assert_ne!(g.roads[0], g.roads[1]);
            assert!(!g.roads.contains(&g.road));
            let chosen = g.roads[1];
            action(&mut g, 2);
            assert_eq!((g.road, g.mirror, g.god.kind, g.raid), (chosen, 1, 4, 0));
        }
    }

    #[test]
    fn last_moment_counter_once_even_on_overlap() {
        let mut g = start();
        g.phase = 0;
        g.blast = 2.;
        for kind in [10, 12, 18, 21] {
            g.fx(kind, g.hero.p, g.hero.p, 3., 0.005);
        }
        assert!(g.can_counter());
        simulate(
            &mut g,
            Input {
                dash: 1,
                ..Input::default()
            },
            0.008,
        );
        assert_eq!(
            (g.hero.hp, g.mana, g.blast, g.fulfilled),
            (150., 100., 0., 1)
        );
        assert_eq!(g.god.hp, 1050. * (1. - 0.055));
        assert!(!g.can_counter());
        g.mana = 0.;
        simulate(&mut g, Input::default(), 0.008);
        assert_eq!(g.mana, 0.);
    }
    #[test]
    fn no_counter_on_early_dodge_cooldown_fire_or_near_miss() {
        for (kind, delay, x, cd) in [
            (12, 0.25, 0., 0.),
            (10, 0.1, 0., 1.),
            (19, 0.2, 0., 0.),
            (21, 0.1, 4., 0.),
        ] {
            let mut g = start();
            g.phase = 0;
            g.dash = cd;
            g.fx(kind, v(x, 3.), g.hero.p, 3., delay);
            simulate(
                &mut g,
                Input {
                    dash: 1,
                    ..Input::default()
                },
                0.008,
            );
            assert_eq!((g.god.hp, g.counter), (1050., 0.));
        }
    }
    #[test]
    fn change_hero_preserves_relic_and_health_fraction() {
        let mut g = start();
        g.phase = 2;
        g.hero.maxhp = 200.;
        g.hero.hp = 100.;
        for (kind, hp) in [(7, 185.), (8, 170.), (0, 200.)] {
            action(&mut g, 12);
            assert_eq!((g.hero.kind, g.hero.maxhp, g.hero.hp), (kind, hp, hp / 2.));
        }
        action(&mut g, 5);
        action(&mut g, 12);
        assert_eq!(g.hero.kind, 0);
    }
    #[test]
    fn oath_rewards_once_and_counts_only_current_battle() {
        let mut g = start();
        g.phase = 2;
        action(&mut g, 11);
        action(&mut g, 5);
        action(&mut g, 11);
        assert_eq!(g.oath, 1);
        g.combo = 10;
        g.check_oath();
        g.check_oath();
        assert_eq!(g.gold, 175);
        g.kills = 17;
        g.advance();
        g.oath = 2;
        g.core.hp = 10.;
        g.check_oath();
        assert_eq!(g.fulfilled, 0);
        g.kills += 6;
        g.check_oath();
        assert_eq!((g.core.hp, g.tower[0].hp), (60., 0.));
    }

    #[test]
    fn spell_catalogue_is_unique_and_fits_the_arena() {
        let mut names = std::collections::HashSet::new();
        let mut shapes = std::collections::HashSet::new();
        for id in 0..100 {
            let mut signature = vec![];
            for p in [v(0., 3.), v(-12.6, 10.6), v(12.6, -8.6), v(4., -3.)] {
                let marks = script(id, p);
                assert!(
                    !marks.is_empty() && marks.len() <= 24,
                    "{id} {}",
                    marks.len()
                );
                for m in marks {
                    assert!(
                        m.a.x.is_finite()
                            && m.a.z.is_finite()
                            && m.b.x.is_finite()
                            && m.b.z.is_finite()
                    );
                    assert!(
                        m.r > 0. && (0.8..=2.65).contains(&m.delay),
                        "{id} {}",
                        m.delay
                    );
                    if (28..=30).contains(&m.kind) {
                        assert!(m.a.dist(m.a.bound()) < 0.01);
                    }
                    signature.push((
                        m.kind,
                        m.a.x.to_bits(),
                        m.a.z.to_bits(),
                        m.b.x.to_bits(),
                        m.b.z.to_bits(),
                        m.r.to_bits(),
                        m.delay.to_bits(),
                    ));
                }
            }
            assert!(shapes.insert(signature), "duplicate script {id}");
            let mut g = start();
            g.phase = 0;
            g.mirror = 1;
            g.god.kind = 4;
            g.practice = id + 1;
            g.cd = 0.;
            simulate(&mut g, Input::default(), 0.008);
            assert_eq!(g.spell, id + 1);
            assert!(names.insert(g.title) && g.title[0] != 0 && g.hint[0] != 0);
            for _ in 0..340 {
                simulate(&mut g, Input::default(), 0.008);
            }
            assert_eq!(g.phase, 0);
            assert!(g.timer <= 0.);
        }
    }
    #[test]
    fn shuffled_spells_persist_across_battles() {
        let mut g = start();
        let mut prev = -1;
        for _ in 0..3 {
            let mut ids = std::collections::HashSet::new();
            for i in 0..100 {
                if i % 4 == 0 {
                    g.advance();
                }
                let id = g.draw_spell();
                assert_ne!(id, prev);
                assert!(ids.insert(id));
                prev = id;
            }
        }
    }
    #[test]
    fn ritual_objects_require_the_correct_response() {
        for kind in 28..=30 {
            for solve in [false, true] {
                let mut g = start();
                g.phase = 0;
                g.timer = 1.;
                let q = g.hero.p.add(v(1., 0.), 2.);
                g.fx(kind, q, q, 0.8, 0.05);
                if kind == 28 && solve {
                    g.hero.p = q;
                }
                let input = Input {
                    aim: q,
                    dash: (solve && kind == 29) as i32,
                    attack: (solve && kind == 30) as i32,
                    ..Input::default()
                };
                simulate(&mut g, input, 0.01);
                for _ in 0..6 {
                    simulate(&mut g, Input::default(), 0.01);
                }
                assert_eq!(g.hero.hp == g.hero.maxhp, solve, "{kind}");
            }
        }
    }
    #[test]
    fn directive_checks_and_raid_chance() {
        let mut g = start();
        g.phase = 0;
        g.condition = 1;
        g.timer = 0.01;
        simulate(
            &mut g,
            Input {
                movement: v(1., 0.),
                ..Input::default()
            },
            0.012,
        );
        assert!(g.hero.hp < 150.);
        g.condition = 7;
        g.timer = 0.01;
        g.fx(20, g.hero.p, g.hero.p, 4., 1.);
        simulate(&mut g, Input::default(), 0.012);
        assert_eq!(g.met, 1);
        let mut n = 0;
        for seed in (1..=20000).step_by(2) {
            reset(&mut g, seed, 0, 0, 0);
            n += g.raid;
        }
        assert!((4300..4700).contains(&n), "{n}");
    }

    #[test]
    fn slicer_drop_rate_and_immortal_boss() {
        let mut n = 0;
        for seed in 1..=10000 {
            n += arrive(seed).slayer;
        }
        assert!((9860..9940).contains(&n), "{n}");
        let mut g = arrive(10);
        for _ in 0..181 {
            simulate(&mut g, Input::default(), 0.01);
        }
        g.god.hp = 1e20;
        g.god.maxhp = g.god.hp;
        g.hero.hp = 1.;
        g.core.hp = 1.;
        g.fx(10, g.hero.p, g.hero.p, 5., 0.001);
        g.fx(10, g.core.p, g.core.p, 5., 0.001);
        for _ in 0..720 {
            simulate(
                &mut g,
                Input {
                    smite: 1,
                    ..Input::default()
                },
                0.01,
            );
        }
        assert_eq!(
            (g.phase, g.god.hp, g.gold, g.core.hp, g.hero.hp),
            (3, 0., 195, 1., 1.)
        );
    }

    #[test]
    fn skip_preserves_all_rewards() {
        for seed in [5, 10] {
            let run = |skip: bool| {
                let mut g = arrive(seed);
                while g.phase == 8 {
                    simulate(&mut g, Input::default(), 0.01);
                }
                simulate(
                    &mut g,
                    Input {
                        smite: 1,
                        ..Input::default()
                    },
                    0.01,
                );
                if skip {
                    action(&mut g, 5);
                }
                for _ in 0..710 {
                    simulate(&mut g, Input::default(), 0.01);
                    if g.phase == 3 {
                        break;
                    }
                }
                assert_eq!((g.god.hp, g.phase, g.fx[72].kind), (0., 3, 34));
                (g.gold, g.mana, g.kills, g.hero.hp, g.core.hp)
            };
            assert_eq!(run(true), run(false));
        }
    }
}

mod integrity;
use integrity::Profile;
mod save;
