//! Deterministic 3D simulation. All mutable state belongs to the caller.
use std::ops::{Add, Mul, Sub};

#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct Vec {
    x: f32,
    y: f32,
    z: f32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Unit {
    pos: Vec,
    vel: Vec,
    hp: f32,
    shield: f32,
    flash: f32,
    kind: i32,
    victim: i32,
    since_hit: f32,
}

#[repr(C)]
pub struct Game {
    pos: Vec,
    vel: Vec,
    yaw: f32,
    pitch: f32,
    roll: f32,
    hp: f32,
    shield: f32,
    heat: f32,
    energy: f32,
    boost: f32,
    time: f32,
    shot: f32,
    hurt: f32,
    hyper: f32,
    target: i32,
    kills: i32,
    rescued: i32,
    status: i32,
    unit_count: i32,
    priority: i32,
    assist: i32,
    formation: i32,
    model: i32,
    mission: i32,
    cold: i32,
    units: [Unit; 64],
    anchor: Vec,
    momentum: Vec,
    anchor_yaw: f32,
    anchor_pitch: f32,
    warp_cd: f32,
    drive_cd: f32,
    fire_cd: f32,
    quiet: f32,
    inertia: i32,
    reactor: i32,
    victim: i32,
    recharge_delay: f32,
    contact: Vec,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Input {
    turn: f32,
    lift: f32,
    throttle: f32,
    strafe: f32,
    fire: i32,
    boost: i32,
    track: i32,
    action: i32,
}

fn v(x: f32, y: f32, z: f32) -> Vec {
    Vec { x, y, z }
}
impl Add for Vec {
    type Output = Self;
    fn add(self, b: Self) -> Self {
        v(self.x + b.x, self.y + b.y, self.z + b.z)
    }
}
impl Sub for Vec {
    type Output = Self;
    fn sub(self, b: Self) -> Self {
        v(self.x - b.x, self.y - b.y, self.z - b.z)
    }
}
impl Mul<f32> for Vec {
    type Output = Self;
    fn mul(self, k: f32) -> Self {
        v(self.x * k, self.y * k, self.z * k)
    }
}
impl Vec {
    fn dot(self, b: Self) -> f32 {
        self.x * b.x + self.y * b.y + self.z * b.z
    }
    fn len(self) -> f32 {
        self.dot(self).sqrt()
    }
    fn norm(self) -> Self {
        self * (1. / self.len().max(0.001))
    }
    fn limit(self, k: f32) -> Self {
        self * (k / self.len().max(k))
    }
    fn blend(self, b: Self, k: f32) -> Self {
        self + (b - self) * k
    }
}

impl Game {
    fn basis(&self) -> (Vec, Vec, Vec) {
        let (s, c) = self.yaw.sin_cos();
        let (h, t) = self.pitch.sin_cos();
        (v(c, 0., -s), v(-s * h, t, -c * h), v(s * t, h, c * t))
    }

    fn spawn(&mut self, kind: i32, pos: Vec) {
        let shield = match kind {
            1 => 35.,
            4 => 100.,
            _ => 0.,
        };
        self.units[self.unit_count as usize] = Unit {
            pos,
            kind,
            hp: 100.,
            shield,
            ..Default::default()
        };
        self.unit_count += 1;
    }

    fn live(&self) -> &[Unit] {
        &self.units[..self.unit_count as usize]
    }

    fn select(&mut self, cycle: bool) {
        let mut score = f32::INFINITY;
        let mut selected = -1;
        for (i, u) in self.live().iter().enumerate() {
            if u.hp <= 0. || !matches!(u.kind, 0 | 1 | 3) {
                continue;
            }
            let rank = if cycle {
                (i as i32 - self.target - 1).rem_euclid(self.unit_count) as f32
            } else {
                (u.pos - self.pos).len() - if u.kind == 3 { 5000. } else { 0. }
            };
            if rank < score {
                score = rank;
                selected = i as i32;
            }
        }
        self.target = selected;
    }

    fn jump(&mut self, destination: Vec) {
        let offset = destination - self.pos;
        for u in &mut self.units[..self.unit_count as usize] {
            if u.kind == 2 {
                u.pos = (u.pos + offset).limit(1380.);
            }
        }
        self.pos = destination;
    }
    fn action(&mut self, key: i32) {
        match key {
            1 => self.select(true),
            2 => {
                self.assist ^= 1;
                if self.assist == 1 {
                    self.select(false);
                }
            }
            3 => self.priority = (self.priority + 1) % 4,
            4 if self.hyper > 0. => self.hyper = 0.,
            4 if self.energy >= 35. && self.drive_cd == 0. && self.warp_cd <= 7. => {
                self.hyper = 1.65;
                self.drive_cd = 7.65;
                self.energy -= 35.;
                self.recharge_delay = 2.;
            }
            5 => self.formation = (self.formation + 1) % 3,
            6 if self.warp_cd > 7. => {
                self.jump(self.anchor);
                self.vel = self.momentum;
                self.yaw = self.anchor_yaw;
                self.pitch = self.anchor_pitch;
                self.warp_cd = 7.;
            }
            6 if self.warp_cd == 0. && self.hyper == 0. => {
                let destination = self.pos + self.basis().2 * 240.;
                if destination.len() < 1380. {
                    self.anchor = self.pos;
                    self.momentum = self.vel;
                    self.anchor_yaw = self.yaw;
                    self.anchor_pitch = self.pitch;
                    self.jump(destination);
                    self.warp_cd = 10.;
                }
            }
            7 if self.energy >= 40. => {
                match self.priority {
                    0 if self.hp < 100. => self.hp = (self.hp + 22.).min(100.),
                    1 if self.boost < 100. => self.boost = (self.boost + 65.).min(100.),
                    2 if self.heat > 0. => self.heat = 0.,
                    3 if self.shield < 100. => self.shield = (self.shield + 54.).min(100.),
                    _ => return,
                }
                self.energy -= 40.;
                self.recharge_delay = 2.;
            }
            8 => self.inertia ^= 1,
            _ => (),
        }
    }

    fn fly(&mut self, input: Input, dt: f32) {
        let model = self.model as usize;
        let mut turn = input.turn;
        let mut lift = input.lift;
        let mut cruise = 72. + input.throttle * 65.;
        let tracking = self.target >= 0 && (self.assist == 1 || input.track != 0);
        if tracking {
            let u = self.units[self.target as usize];
            let d = u.pos - self.pos;
            let angle = d.x.atan2(d.z) - self.yaw;
            turn += angle.sin().atan2(angle.cos()) * 2.7;
            lift += (d.norm().y.clamp(-1., 1.).asin() - self.pitch) * 2.7;
            if input.throttle.abs() < 0.1 {
                let gap = d.len() - if u.kind == 3 { 0. } else { 180. };
                cruise = if turn.hypot(lift) > 0.9 {
                    16.
                } else {
                    (gap * 1.7).clamp(-42., 135.)
                };
            }
        }
        let agility = [2.35, 2.88, 1.96][model] * if self.hyper > 0. { 0.41 } else { 1. };
        self.yaw += turn.clamp(-1., 1.) * dt * agility;
        self.pitch = (self.pitch + lift.clamp(-1., 1.) * dt * agility).clamp(-1.53, 1.53);
        self.roll += (-turn.clamp(-1., 1.) * 0.67 - input.strafe * 0.32 - self.roll) * dt * 7.;
        let (right, _, forward) = self.basis();
        let boosting = input.boost != 0 && self.boost > 0. && self.hyper == 0.;
        if self.hyper > 0. {
            cruise = 560.;
        } else if boosting {
            cruise = [221., 299., 195.][model];
            self.boost = (self.boost - 36. * dt).max(0.);
        } else if input.boost == 0 {
            let refill = [20., 33., 11., 20.][self.priority as usize];
            self.boost = (self.boost + refill * dt).min(100.);
        }
        self.vel = if self.inertia != 0 && !boosting && self.hyper == 0. && !tracking {
            (self.vel + (right * input.strafe + forward * input.throttle) * dt * 88.).limit(315.)
        } else {
            self.vel.blend(
                forward * cruise + right * input.strafe * 62.,
                1. - (-5.4 * dt).exp(),
            )
        };
        self.pos = self.pos + self.vel * dt;
        if self.pos.len() > 1400. {
            let n = self.pos.norm();
            self.pos = n * 1399.;
            self.vel = n * (-80.);
            self.yaw = (-n.x).atan2(-n.z);
            self.pitch = (-n.y).asin();
            self.hyper = 0.;
        }
    }

    fn hit(&mut self, i: usize, amount: f32) {
        let u = &mut self.units[i];
        let damage = amount
            * match u.kind {
                1 => 0.72,
                4 => 0.48,
                _ => 1.,
            };
        let blocked = damage.min(u.shield);
        u.shield -= blocked;
        u.hp = (u.hp - damage + blocked).max(0.);
        u.flash = 1.;
        u.since_hit = 0.;
        if u.hp <= 0. && u.kind <= 1 {
            self.kills += 1;
        }
    }

    fn fire(&mut self) {
        if self.fire_cd > 0. {
            return;
        }
        self.shot = 1.;
        self.victim = -1;
        self.heat = (self.heat + 7.7).min(100.);
        self.fire_cd = if self.heat >= 100. { 1.24 } else { 0.105 };
        let mut best = 0.986;
        let mut victim = None;
        let aim = self.basis().2;
        for (i, u) in self.live().iter().enumerate() {
            if u.kind > 1 || u.hp <= 0. {
                continue;
            }
            let off = u.pos - self.pos;
            let align = aim.dot(off.norm()) + if i as i32 == self.target { 0.006 } else { 0. };
            if align > best && off.len() < 680. {
                best = align;
                victim = Some(i);
            }
        }
        if let Some(i) = victim {
            self.victim = i as i32;
            let u = self.units[i];
            let pressure = if u.kind == 1
                && u.shield == 0.
                && u.since_hit < 3.6
                && (u.pos - self.pos).len() <= 125.
            {
                1.65
            } else {
                1.
            };
            self.hit(i, [19., 17., 23.][self.model as usize] * pressure);
        }
    }

    fn fleet(&mut self, dt: f32) {
        let (right, up, forward) = self.basis();
        let mut wing = 0;
        for i in 0..self.unit_count as usize {
            let u = self.units[i];
            self.units[i].flash = u.flash.signum() * (u.flash.abs() - dt * 4.).max(0.);
            if u.hp <= 0. {
                continue;
            }
            let phase = i as f32 * 2.39;
            let beat = |period: f32| {
                ((self.time + phase) / period).floor()
                    != ((self.time + phase - dt) / period).floor()
            };
            let desired = match u.kind {
                0 | 1 => {
                    // Low emissions defeat distant acquisition, not visual contact.
                    let hidden = self.cold == 1 && (self.pos - u.pos).len() > 215.;
                    let bomber = self.mission == 2 && (i % 3 != 1 || hidden);
                    let goal = if bomber {
                        self.units[0].pos
                    } else if hidden {
                        self.contact
                    } else {
                        self.pos
                    };
                    if u.kind == 1 {
                        self.units[i].since_hit += dt;
                        if u.since_hit >= 5. {
                            self.units[i].shield = (u.shield + 8. * dt).min(35.);
                        }
                    }
                    let delta = goal - u.pos;
                    let dist = delta.len();
                    let heavy = u.kind == 1;
                    let speed = if heavy { 54. } else { 93. };
                    let radial = delta.norm();
                    let side = v(-radial.z, 0., radial.x) * if i % 2 == 0 { 1. } else { -1. };
                    let mut lateral = if u.flash > 0.2 { 76. } else { 29. };
                    if dist > 480. {
                        lateral *= 0.5;
                    }
                    let period = if heavy { 2.15 } else { 1.62 };
                    if dist < 515. && (bomber || !hidden) && beat(period) {
                        if self.units[i].flash <= 0. {
                            self.units[i].flash = -1.;
                            self.units[i].victim = if bomber { 0 } else { -1 };
                        }
                        let amount = if heavy { 14. } else { 7. };
                        if bomber {
                            self.hit(0, amount);
                        } else {
                            let transverse = (self.vel - radial * radial.dot(self.vel)).len();
                            let evasion = (transverse / 170.).min(0.78);
                            let damage = amount
                                * 0.43
                                * [1., 1.10, 0.69][self.model as usize]
                                * (1. - evasion);
                            let shield = self.shield.min(damage);
                            self.shield -= shield;
                            self.hp = (self.hp - damage + shield).max(0.);
                            self.hurt = 1.;
                            self.quiet = 3.7;
                        }
                    }
                    let offset = if hidden && !bomber {
                        130.
                    } else if heavy {
                        293.
                    } else {
                        172.
                    };
                    radial * ((dist - offset) * 0.65).clamp(-speed, speed)
                        + side * lateral
                        + v(0., (self.time + phase).sin() * 17., 0.)
                }
                2 => {
                    let sign = if wing % 2 == 0 { -1. } else { 1. };
                    wing += 1;
                    let home = match self.formation {
                        1 => self.pos + right * (sign * 88.) + forward * 25.,
                        2 if self.mission == 2 => {
                            self.units[0].pos + right * (sign * 80.) + up * 38.
                        }
                        2 => self.pos + forward * 105. + up * (sign * 35.),
                        _ => self.pos + right * (sign * 42.) + up * 9. + forward * 19.,
                    };
                    if beat(0.68) {
                        let mut best = f32::INFINITY;
                        let mut mark = None;
                        for (j, t) in self.live().iter().enumerate() {
                            if t.hp <= 0. || t.kind > 1 {
                                continue;
                            }
                            let d = (t.pos - u.pos).len();
                            if d > 420. {
                                continue;
                            }
                            let rank = d - if self.formation == 0 && j as i32 == self.target {
                                500.
                            } else {
                                0.
                            };
                            if rank < best {
                                best = rank;
                                mark = Some(j);
                            }
                        }
                        if let Some(j) = mark {
                            self.units[i].victim = j as i32;
                            self.hit(j, 9.);
                            self.units[i].flash = -1.;
                        }
                    }
                    ((home - u.pos) * 3.4).limit(310.)
                }
                3 => {
                    if (u.pos - self.pos).len() <= 36. {
                        self.units[i].hp = 0.;
                        self.rescued += 1;
                    }
                    continue;
                }
                _ => v(18. * (self.time * 0.2).cos(), 0., 8.),
            };
            let unit = &mut self.units[i];
            unit.vel = u.vel.blend(desired, 1. - (-dt * 4.).exp());
            unit.pos = (u.pos + unit.vel * dt).limit(1330.);
        }
    }

    fn tick(&mut self, input: Input, dt: f32) {
        self.time += dt;
        for cooldown in [
            &mut self.recharge_delay,
            &mut self.drive_cd,
            &mut self.warp_cd,
            &mut self.hyper,
            &mut self.quiet,
            &mut self.fire_cd,
        ] {
            *cooldown = (*cooldown - dt).max(0.);
        }
        self.shot = (self.shot - 10. * dt).max(0.);
        self.hurt = (self.hurt - 3. * dt).max(0.);
        let priority = self.priority as usize;
        self.fly(input, dt);
        self.cold = (self.inertia != 0
            && priority == 2
            && self.vel.len() < 35.
            && input.fire == 0
            && self.heat < 15.) as i32;
        let cooling = if self.fire_cd > 0.12 {
            67.
        } else {
            [29., 29., 42., 18.][priority]
        };
        self.heat = (self.heat - cooling * dt).max(0.);
        if self.quiet == 0. {
            self.shield = (self.shield + dt * [7., 3.5, 7., 12.][priority]).min(100.);
        }
        if self.cold == 0 {
            self.contact = self.pos;
        }
        if self.hyper == 0. && self.cold == 0 && self.recharge_delay == 0. {
            let rate = 5. + self.reactor as f32 * 2.;
            self.energy = (self.energy
                + rate
                    * dt
                    * if input.boost != 0 || self.heat > 70. {
                        0.4
                    } else {
                        1.
                    })
            .min(100.);
        }
        if input.fire != 0 {
            self.fire();
        }
        self.fleet(dt);
        if self.target < 0 || self.units[self.target as usize].hp <= 0. {
            self.select(false);
        }
        if self.hp <= 0. || self.mission == 2 && self.units[0].hp <= 0. {
            self.status = 2;
        } else if self.target < 0 {
            self.status = 1;
        }
    }
}

fn new_game(model: i32, mission: i32) -> Game {
    // Game is only repr(C) integers and floats. All-zero is valid for each field.
    let mut g: Game = unsafe { std::mem::zeroed() };
    g.model = model.clamp(0, 2);
    g.mission = mission.clamp(0, 2);
    g.hp = 100.;
    g.shield = 100.;
    g.energy = 100.;
    g.boost = 100.;
    g.vel = v(0., 0., 68.);
    if g.mission == 2 {
        g.spawn(4, v(-112., -44., 162.));
    }
    if g.mission == 0 {
        for pos in [v(35., 12., 245.), v(-222., 91., 505.), v(165., -58., 666.)] {
            g.spawn(3, pos);
        }
    }
    for s in [-1., 1.] {
        g.spawn(2, v(s * 42., 9., 19.));
    }
    for i in 0..[6, 13, 11][g.mission as usize] {
        let angle = i as f32 * 2.39;
        let spread = if i == 0 { 0. } else { 128. + i as f32 * 28. };
        let z = 302. + (i % 5) as f32 * 111. + (i / 5) as f32 * 158.;
        g.spawn(
            if i % 4 == 3 { 1 } else { 0 },
            v(angle.cos() * spread, angle.sin() * spread * 0.5, z),
        );
    }
    g.select(false);
    g
}

/// Caller provides writable storage for one Game, possibly uninitialized.
#[no_mangle]
pub unsafe extern "C" fn start_game(g: *mut Game, model: i32, mission: i32) {
    g.write(new_game(model, mission));
}

#[no_mangle]
pub extern "C" fn step_game(g: &mut Game, input: Input, dt: f32) {
    if g.status != 0 || !dt.is_finite() || dt < 0. {
        return;
    }
    g.action(input.action);
    let dt = dt.min(0.25);
    let n = (dt * 120.).ceil() as i32;
    for _ in 0..n {
        g.tick(input, dt / n as f32);
        if g.status != 0 {
            break;
        }
    }
}

#[no_mangle]
pub extern "C" fn project(g: &Game, p: Vec, x: &mut f32, y: &mut f32, depth: &mut f32) -> bool {
    let (right, up, forward) = g.basis();
    let delta = p - g.pos;
    *depth = delta.dot(forward);
    if *depth <= 0.1 {
        return false;
    }
    *x = 800. + delta.dot(right) * 730. / *depth;
    *y = 450. - delta.dot(up) * 730. / *depth;
    true
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn systems_and_wing() {
        let mut g = new_game(0, 0);
        let before = g.units[3].pos;
        act(&mut g, 6);
        assert!((g.units[3].pos - before - g.pos).len() < 0.01);
        act(&mut g, 6);
        assert!((g.units[3].pos - before).len() < 0.01);
        g.reactor = 3;
        g.energy = 40.;
        step_game(&mut g, Input::default(), 0.2);
        assert!((g.energy - 42.2).abs() < 0.01);
        g.units[8].shield = 0.;
        g.units[8].since_hit = 5.;
        step_game(&mut g, Input::default(), 0.2);
        assert!(g.units[8].shield > 1.);
    }

    #[test]
    fn sorties() {
        let mut failures = 0;
        for mission in 0..3 {
            for model in 0..3 {
                let mut g = new_game(model, mission);
                step_game(
                    &mut g,
                    Input {
                        action: 2,
                        ..Default::default()
                    },
                    0.,
                );
                for _ in 0..5400 {
                    let fire = (g.heat < 91. && g.units[g.target as usize].kind <= 1) as i32;
                    step_game(
                        &mut g,
                        Input {
                            fire,
                            ..Default::default()
                        },
                        1. / 60.,
                    );
                    if g.status != 0 {
                        break;
                    }
                }
                println!(
                    "mission {mission} model {model} status {} kills {} pods {} hull {} time {}",
                    g.status, g.kills, g.rescued, g.hp, g.time
                );
                if g.status != 1 {
                    failures += 1;
                }
            }
        }
        assert_eq!(failures, 0);
    }

    fn act(g: &mut Game, action: i32) {
        step_game(
            g,
            Input {
                action,
                ..Default::default()
            },
            0.,
        );
    }

    #[test]
    fn layout_projection_and_warp() {
        assert_eq!(std::mem::size_of::<Game>(), 3264);
        assert_eq!(std::mem::size_of::<Input>(), 32);
        let mut g = new_game(0, 1);
        g.yaw = 1.2;
        g.pitch = 0.3;
        let (_, _, forward) = g.basis();
        let (mut x, mut y, mut z) = (0., 0., 0.);
        assert!(project(&g, forward * 200., &mut x, &mut y, &mut z));
        assert!((x - 800.).abs() < 0.01 && (y - 450.).abs() < 0.01);
        assert!(!project(&g, forward * (-100.), &mut x, &mut y, &mut z));
        act(&mut g, 6);
        assert!((g.pos.len() - 240.).abs() < 0.01);
        step_game(&mut g, Input::default(), 0.2);
        act(&mut g, 6);
        assert_eq!(g.pos.len(), 0.);
        assert_eq!(g.vel.z, 68.);
        assert_eq!(g.warp_cd, 7.);
    }

    #[test]
    fn energy_and_cold() {
        let mut g = new_game(1, 1);
        act(&mut g, 4);
        assert_eq!(g.energy, 65.);
        step_game(&mut g, Input::default(), 0.25);
        assert!(g.vel.len() > 350.);
        act(&mut g, 4);
        g.vel = Vec::default();
        act(&mut g, 8);
        act(&mut g, 3);
        act(&mut g, 3);
        g.heat = 82.;
        act(&mut g, 7);
        assert_eq!(g.heat, 0.);
        step_game(&mut g, Input::default(), 0.1);
        assert_eq!(g.cold, 1);
        step_game(
            &mut g,
            Input {
                fire: 1,
                ..Default::default()
            },
            0.1,
        );
        assert_eq!(g.cold, 0);
    }

    #[test]
    fn unattended_carrier_can_fall() {
        let mut g = new_game(2, 2);
        for _ in 0..300 {
            step_game(&mut g, Input::default(), 0.1);
            if g.status != 0 {
                break;
            }
        }
        assert_eq!(g.status, 2);
        assert!(g.units[0].hp <= 0.);
    }

    #[test]
    fn cold_is_not_invisibility() {
        for distance in [80., 400.] {
            let mut g = new_game(0, 1);
            g.unit_count = 1;
            g.units[0].kind = 0;
            g.units[0].pos = v(0., 0., distance);
            g.target = 0;
            g.vel = Vec::default();
            g.inertia = 1;
            g.priority = 2;
            g.time = 1.619;
            step_game(&mut g, Input::default(), 0.005);
            assert_eq!(g.cold, 1);
            assert_eq!(g.shield < 100., distance < 215.);
            assert_eq!(g.units[0].flash < 0., distance < 215.);
        }
    }
}
