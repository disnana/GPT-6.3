// GODBREAK combat simulation. All times in seconds, XZ in arena metres.
// C owns one plain-old-data snapshot. No pointers or allocations cross the ABI.
#[repr(C)]
#[derive(Copy, Clone, Default, Debug)]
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
#[derive(Copy, Clone, Default)]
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
#[derive(Clone, Copy, Default)]
struct Effect {
    a: V,
    b: V,
    radius: f32,
    life: f32,
    duration: f32,
    kind: i32,
}
#[repr(C)]
pub struct Game {
    hero: Unit,
    god: Unit,
    core: Unit,
    mob: [Unit; 48],
    tower: [Unit; 10],
    fx: [Effect; 128],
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
        // The first 24 entries are reserved for damaging telegraphs. Cosmetic events never erase them.
        let idx = if matches!(k, 10 | 12) {
            self.fx[..24]
                .iter()
                .position(|f| f.life <= 0.)
                .expect("telegraph limit")
        } else {
            self.slot = (self.slot + 1) % 104;
            24 + self.slot as usize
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
        if self.stage % 4 == 0 {
            self.god.kind = 4;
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
    fn power(&self) -> f32 {
        1. + self.r(0) * 0.32 + self.level[0] as f32 * 0.12 + 0.035 * (self.stage - 1) as f32
    }
    fn damage(&mut self, i: usize, amount: f32, ice: bool) {
        if i == 48 {
            if self.god.hp <= 0. {
                return;
            }
            // Crossing half health calls a guard wave once. Towers can break the ward.
            let ward = self.mob.iter().any(|u| u.hp > 0. && u.tier == 2);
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
                self.fx(6, pos, pos, 1.3, 0.5);
                self.emit(6);
                self.kills += 1;
                self.gold += 7 + self.relic[6] * 3;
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
        let n = (2 + stage / 2).min(8);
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
            self.hero.hurt(d);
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
        let radius = 2.45 + 0.09 * wave as f32;
        if self.god.kind == 4 {
            // Lock both positions now. Crossing the centre later cannot retarget the echo.
            self.cd = self.cd.max(2.55);
            self.warn = 2.;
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
            let scale = (1. + self.r(7) * 0.45)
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
    fn player(&mut self, i: Input, dt: f32) {
        let p = self.hero.p;
        let dir = i.movement.unit();
        self.hero.p = p
            .add(dir, dt * if self.hero.slow > 0. { 4.8 } else { 8. })
            .bound();
        let mut q = i.aim;
        let active = self.phase == 0;
        let target = if i.autoaim != 0 && active {
            self.aim(self.hero.p, 4.8)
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
            self.dash = 2. / (1. + 0.3 * self.r(11));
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
        if (i.attack != 0 || target.is_some()) && self.hero.cd <= 0. {
            self.hero.cd = 0.32 / (1. + 0.25 * self.r(1));
            self.hero.swing = 1.;
            let f = p.towards(q);
            self.fx(0, p, p.add(f, 4.), 4.8, 0.24);
            self.emit(2);
            let mut hit = false;
            let d = power
                * 39.
                * if self.pair(0) && self.combo % 3 == 2 {
                    2.
                } else {
                    1.
                };
            for n in 0..49 {
                let b = self.pos(n);
                if (n < 48 && self.mob[n].hp <= 0.) || p.dist(b) >= if n == 48 { 6.6 } else { 4.8 }
                {
                    continue;
                }
                let u = p.towards(b);
                if f.x * u.x + f.z * u.z < 0.12 && p.dist(b) > 1.5 {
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
                self.mana += 4.;
            }
        }
        if i.spell != 0 && self.blast <= 0. {
            let r = 3.4 + self.r(4);
            let b = i.aim.bound();
            self.blast = 3.;
            self.aoe(b, r, 91. * power, self.r(4) > 0.);
            self.fx(3, p, b, 1., 0.28);
            self.fx(2, b, b, r, 0.53);
            self.emit(4);
        }
        if i.ult != 0 && self.mana >= 100. {
            let r = if self.pair(8) { 18. } else { 9. };
            self.mana = 0.;
            self.inv = 0.75;
            self.shake = 0.8;
            self.aoe(p, r, (280. + 100. * self.r(9)) * power, false);
            self.fx(2, p, p, r, 0.9);
            self.emit(9);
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
                u.p = u.p.add(u.p.towards(p), dt * speed);
            } else if u.cd <= 0. {
                u.swing = 1.;
                u.cd = 0.96;
                let d = (8. + self.stage as f32 * 1.5) * if u.kind == 3 { 2. } else { 1. };
                if target == 10 {
                    if self.inv <= 0. {
                        self.hero.hurt(d);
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
    fn advance(&mut self) {
        self.stage += 1;
        self.picks = 1;
        self.gold += 75;
        self.next();
    }
}
#[no_mangle]
pub extern "C" fn action(g: &mut Game, key: i32) {
    match (g.phase, key) {
        (1, 7) if g.stage == 1 && g.picks == 2 => {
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
        (2, 5) => {
            g.phase = 0;
            g.emit(1);
        }
        (5, 6) => g.advance(),
        _ => {}
    }
}
#[no_mangle]
pub extern "C" fn cost(g: &Game, p: V) -> i32 {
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
    if !matches!(g.phase, 0 | 2 | 3) {
        return;
    }
    g.time += dt;
    g.shake = (g.shake - dt * 2.).max(0.);
    g.hero.tick(dt);
    g.god.tick(dt);
    g.core.tick(dt);
    g.blast = (g.blast - dt).max(0.);
    g.dash = (g.dash - dt).max(0.);
    g.inv -= dt;
    g.streak -= dt;
    if g.streak <= 0. {
        g.combo = 0;
    }
    g.warn = (g.warn - dt).max(0.);
    for j in 0..128 {
        let e = &mut g.fx[j];
        if e.life <= 0. {
            continue;
        }
        e.life -= dt;
        if e.life <= 0. && matches!(e.kind, 10 | 12) && g.phase == 0 {
            let (p, r, echo) = (e.a, e.radius, e.kind == 12);
            g.strike(p, r, echo);
        }
    }
    if g.phase == 3 {
        g.death += dt;
        if g.death >= 2.5 {
            if g.stage == 1 && g.god.kind == 4 {
                g.phase = 6;
                g.emit(11);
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
        if g.god.hp <= 0. {
            g.phase = 3;
            g.fx[..24].fill(Effect::default());
            g.fx(9, g.god.p, g.god.p, 7., 2.5);
            g.emit(10);
            g.shake = 1.;
            return;
        }
        g.enemies(dt);
    }
    if g.hero.hp <= 0. || g.core.hp <= 0. {
        g.phase = 4;
        g.emit(12);
    }
}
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
        g.stage = 3;
        g.phase = 5;
        action(&mut g, 6);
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
}
