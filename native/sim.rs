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
#[derive(Clone, Copy, Default)]
pub struct EnemyBolt {
    pos: Vec,
    vel: Vec,
    life: f32,
    damage: f32,
    heavy: i32,
    guard: i32,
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
    units: [Unit; 256],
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
    difficulty: i32,
    gear: [i32; 6],
    skill_active: f32,
    skill_cd: f32,
    order: i32,
    chip: [i32; 256],
    part: [i32; 256],
    frame: [i32; 256],
    order_cd: f32,
    order_active: f32,
    pivot: f32,
    pivot_cd: f32,
    dash_cd: f32,
    decoy: Vec,
    decoy_vel: Vec,
    stasis: [f32; 256],
    overdrive: f32,
    hull_hits: i32,
    bolts: [EnemyBolt; 192],
    bolt_count: i32,
    guard_cd: [f32; 256],
    bank: f32,
    armor: f32,
    drive: i32,
    realistic: i32,
    focal: f32,
    counter: f32,
    wreck: [u8; 256],
    port_tier: [i32; 3],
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
    climb: f32,
    bank: f32,
    brake: i32,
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

const SPEED: [f32; 5] = [229., 307., 175., 246., 215.];
const TURN: [f32; 5] = [1., 1.28, 0.73, 1.14, 0.91];
const IMPACT: [f32; 5] = [1., 0.90, 1.05, 0.96, 1.23];
const HULL: [f32; 5] = [100., 76., 160., 85., 110.];
const SHIELD: [f32; 5] = [60., 42., 90., 54., 50.];

// First intersection with a sphere in relative coordinates, including overlap.
fn contact_time(offset: Vec, velocity: Vec, radius: f32) -> f32 {
    let c = offset.dot(offset) - radius * radius;
    if c <= 0. {
        return 0.;
    }
    let b = offset.dot(velocity);
    if b >= 0. {
        return f32::INFINITY;
    }
    let disc = b * b - velocity.dot(velocity) * c;
    if disc < 0. {
        f32::INFINITY
    } else {
        c / (disc.sqrt() - b)
    }
}

impl EnemyBolt {
    fn radius(&self) -> f32 {
        if self.heavy != 0 {
            10.
        } else {
            8.
        }
    }
}

impl Game {
    fn power(&self) -> f32 {
        IMPACT[self.model as usize]
            * (1. + self.gear[0] as f32 * 0.12)
            * if self.gear[5] > 0 { 1.25 } else { 1. }
    }

    fn skill(&mut self) {
        let m = self.model as usize;
        self.skill_cd = [12., 8., 19., 16., 18.][m];
        self.skill_active = [0., 1., 5., 6., 4.][m];
        match m {
            0 => {
                self.heat = 0.;
                self.fire_cd = 0.;
                self.boost = 100.;
            }
            1 => self.vel = self.basis().2 * 350.,
            3 => {
                self.decoy = self.pos;
                self.decoy_vel = self.vel * 0.7 + self.basis().0 * 32.;
            }
            _ => (),
        }
    }

    fn basis(&self) -> (Vec, Vec, Vec) {
        let (s, c) = self.yaw.sin_cos();
        let (h, t) = self.pitch.sin_cos();
        let (r, u) = (v(c, 0., -s), v(-s * h, t, -c * h));
        let (b, a) = self.bank.sin_cos();
        (r * a + u * b, u * a - r * b, v(s * t, h, c * t))
    }

    // Keep the existing C ABI while integrating steering in the cockpit frame.
    // atan2 keeps the horizontal component accurate even near vertical flight.
    fn orient(&mut self, ray: Vec, side: Vec) {
        self.yaw = ray.x.atan2(ray.z);
        self.pitch = ray.y.atan2(ray.x.hypot(ray.z));
        self.bank = 0.;
        let (r, u, _) = self.basis();
        self.bank = side.dot(u).atan2(side.dot(r));
    }

    fn steer(&mut self, x: f32, y: f32, step: f32) {
        let magnitude = x.hypot(y);
        if magnitude < 1e-6 {
            return;
        }
        let (right, up, front) = self.basis();
        let direction = (right * x + up * y) * (1. / magnitude);
        let (s, c) = (step * magnitude).sin_cos();
        // Rotate both forward and right in the same plane, carrying roll over the poles.
        let ray = front * c + direction * s;
        let side = right + (direction * (c - 1.) - front * s) * (x / magnitude);
        self.orient(ray, side);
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
                u.pos = u.pos + offset;
                if self.mission != 3 {
                    u.pos = u.pos.limit(1380.);
                }
            }
        }
        self.pos = destination;
    }
    // Test the original course before applying the lateral impulse. Only the
    // first imminent contact phases out. The rest of a volley still matters.
    fn imminent(&self, mut deadline: f32) -> Option<(usize, f32)> {
        if self.hyper > 0. || self.skill_active > 0. && matches!(self.model, 1 | 2) {
            return None;
        }
        let convoy = self.mission == 2 && self.units[0].kind == 4 && self.units[0].hp > 0.;

        let mut threat = None;
        for (i, b) in self.bolts[..self.bolt_count as usize].iter().enumerate() {
            if b.guard >= 0 {
                continue;
            }
            let t = contact_time(b.pos - self.pos, b.vel - self.vel, b.radius());
            if t <= 0. || t > deadline || t >= b.life {
                continue;
            }
            if convoy && contact_time(b.pos - self.units[0].pos, b.vel - self.units[0].vel, 24.) < t
            {
                continue;
            }
            threat = Some((i, t));
            deadline = t;
        }
        threat
    }
    fn evade_contact(&mut self) {
        if let Some((i, _)) = self.imminent(0.2) {
            let count = self.bolt_count as usize;
            self.bolts.copy_within(i + 1..count, i);
            self.bolt_count -= 1;
            self.counter = 1.5;
            self.boost += 15.;
        }
    }

    fn exit_hyper(&mut self) {
        if self.hyper > 0. {
            self.hyper = 0.;
            self.drive_cd = drive_spec(self.drive).cooldown;
        }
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
            4 if self.hyper > 0. => self.exit_hyper(),
            4 if self.energy >= ftl_cost(self.drive) as f32
                && self.drive_cd == 0.
                && self.warp_cd <= 7. =>
            {
                let spec = drive_spec(self.drive);
                // ABI-compatible active flag, not a countdown. Charge once on entry.
                self.hyper = 1.;
                self.energy -= spec.cost as f32;
                self.recharge_delay = self.recharge_delay.max(2.);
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
                if self.mission == 3 || destination.len() < 1380. {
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
                self.recharge_delay = self.recharge_delay.max(2.);
            }
            8 => self.inertia ^= 1,
            9 if self.skill_cd <= 0. => self.skill(),
            10 if self.order_cd <= 0. => {
                self.order ^= 1;
                self.order_cd = 6.;
                self.order_active = 4.;
            }
            11 if self.pivot_cd <= 0. && self.hyper == 0. => {
                self.pivot = 0.52;
                self.pivot_cd = 2.8;
            }
            12 | 13 if self.dash_cd <= 0. && self.pivot == 0. && self.boost >= 35. => {
                let sign = if key == 12 { -1. } else { 1. };
                self.boost -= 35.;
                self.evade_contact();
                self.vel = self.vel + self.basis().0 * (sign * 255.);
                self.roll = -0.68 * sign;
                self.dash_cd = 1.7;
            }
            _ => (),
        }
    }

    // Integrate thrust in the ship frame. Changing attitude alone never rotates
    // the velocity vector. Dampers trim only the axes the pilot has released.
    fn thrust(&self, input: Input, dt: f32, boost: bool) -> Vec {
        let model = self.model as usize;
        let acceleration = [124., 160., 90., 140., 115.][model];
        if input.brake == 1 {
            let speed = self.vel.len();
            let remaining = (speed - acceleration * 1.8 * dt).max(0.);
            return if remaining > 0. {
                self.vel * (remaining / speed)
            } else {
                Vec::default()
            };
        }
        let (right, up, forward) = self.basis();
        let throttle = if boost && input.throttle.abs() < 0.01 {
            1.
        } else {
            input.throttle
        };
        let lateral = right * input.strafe + up * input.climb;
        let axes = (forward * throttle + lateral).limit(1.);
        let thrust = axes * acceleration * if boost { 2.25 } else { 1. };
        let mut velocity = self.vel;
        if self.inertia != 0 {
            let mut idle = Vec::default();
            for (axis, demand) in [
                (forward, throttle),
                (right, input.strafe),
                (up, input.climb),
            ] {
                if demand.abs() < 0.01 {
                    idle = idle + axis * self.vel.dot(axis);
                }
            }
            velocity = velocity - idle.limit(acceleration * dt);
        }
        // Taper acceleration near the normal-flight envelope while retaining
        // full braking and lateral authority, including after an FTL exit.
        let cap = SPEED[model] * 1.3;
        let coast = velocity.len();
        let next = velocity + thrust * dt;
        let next_speed = next.len();
        if next_speed <= coast {
            return next;
        }
        let headroom = ((cap - coast) / (cap * 0.2)).clamp(0., 1.);
        next * ((coast + (next_speed - coast) * headroom) / next_speed)
    }

    fn fly(&mut self, input: Input, dt: f32) {
        let model = self.model as usize;
        self.bank = (self.bank + input.bank * dt * 1.85) % std::f32::consts::TAU;
        let (s, c) = self.bank.sin_cos();
        let mut turn = c * input.turn - s * input.lift;
        let mut lift = s * input.turn + c * input.lift;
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
        let agility = 2.35 * TURN[model] * if self.hyper > 0. { 0.41 } else { 1. };
        let pivoting = self.pivot > 0.;
        if pivoting {
            let curve = |t: f32| t * t * (3. - 2. * t);
            let last = self.pivot;
            self.pivot = (last - dt).max(0.);
            self.yaw += std::f32::consts::PI * (curve(last / 0.52) - curve(self.pivot / 0.52));
            self.roll = std::f32::consts::TAU * curve(self.pivot / 0.52);
        } else {
            let lean = if tracking || input.brake == 2 {
                // Automatic navigation supplies world-space heading and elevation errors.
                self.yaw += turn.clamp(-1., 1.) * dt * agility;
                self.pitch = (self.pitch + lift.clamp(-1., 1.) * dt * agility)
                    .clamp(-std::f32::consts::FRAC_PI_2, std::f32::consts::FRAC_PI_2);
                turn.clamp(-1., 1.)
            } else {
                self.steer(input.turn, input.lift, dt * agility);
                input.turn
            };
            self.roll += (-lean * 0.67 - input.strafe * 0.32 - self.roll) * dt * 7.;
        }
        let (right, up, forward) = self.basis();
        let manual =
            self.realistic == 1 && input.brake != 2 && (self.assist == 0 || input.brake == 1);
        let boosting = input.boost != 0
            && self.boost > 0.
            && self.hyper == 0.
            && !(manual && input.brake == 1);
        if self.hyper > 0. {
            cruise = drive_spec(self.drive).speed;
        } else if boosting {
            cruise = SPEED[model];
            self.boost = (self.boost - 36. * dt).max(0.);
        } else if input.boost == 0 {
            let refill = [20., 33., 11., 20.][self.priority as usize];
            self.boost = (self.boost + refill * dt * self.port_factor(1) * (1. + 0.25 * self.gear[3] as f32)).min(100.);
        }
        self.vel = if pivoting {
            self.vel
        } else if self.skill_active > 0. && model == 1 {
            forward * 330.
        } else if manual && self.hyper == 0. {
            self.thrust(input, dt, boosting)
        } else if self.realistic != 1
            && self.inertia != 0
            && !boosting
            && self.hyper == 0.
            && !tracking
        {
            (self.vel
                + (right * input.strafe + up * input.climb + forward * input.throttle) * dt * 88.)
                .limit(315.)
        } else {
            self.vel.blend(
                forward * cruise + (right * input.strafe + up * input.climb) * 62.,
                1. - (-5.4 * dt).exp(),
            )
        };
        self.pos = self.pos + self.vel * dt;
        if self.mission != 3 && self.pos.len() > 1400. {
            let n = self.pos.norm();
            self.pos = n * 1399.;
            self.vel = n * (-80.);
            self.yaw = (-n.x).atan2(-n.z);
            self.pitch = (-n.y).asin();
            self.exit_hyper();
        }
    }

    fn hit(&mut self, i: usize, amount: f32) {
        if self.units[i].hp <= 0. || !(amount > 0. && amount.is_finite()) {
            return;
        }
        let u = &mut self.units[i];
        // Elite shielding belongs only to hostile craft, never to escorts or pods.
        let elite = self.difficulty == 4 && matches!(u.kind, 0 | 1);
        let damage = amount
            * if elite { 0.8 } else { 1. }
            * match u.kind {
                1 => 0.72,
                4 => 0.48,
                _ => 1.,
            };
        let blocked = damage.min(u.shield);
        u.shield -= blocked;
        let remaining = u.hp - damage + blocked;
        u.hp = remaining.max(0.);
        u.flash = 1.;
        u.since_hit = 0.;
        if u.hp <= 0. && u.kind <= 1 {
            self.kills += 1;
            // Overwhelming damage leaves no recoverable frame. An intact
            // heavy ship can yield an entire core instead of just circuitry.
            self.wreck[i] = if remaining < -55. {
                0
            } else if u.kind == 1 && remaining >= -12. {
                3
            } else if u.kind == 1 || remaining >= -8. {
                2
            } else {
                1
            };
        }
    }

    fn fire(&mut self) {
        if self.fire_cd > 0. {
            return;
        }
        self.shot = 1.;
        self.victim = -1;
        if self.overdrive <= 0. {
            self.heat = (self.heat + 7.7).min(100.);
        }
        self.fire_cd = if self.heat >= 100. {
            1.24
        } else if self.counter > 0. {
            0.070
        } else {
            0.105
        };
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
            self.hit(
                i,
                19. * self.power() * pressure * if self.overdrive > 0. { 1.55 } else { 1. },
            );
        }
    }

    fn launch_bolt(&mut self, shooter: Unit, goal: Vec, lead: Vec, damage: f32) {
        let index = self.bolt_count as usize;
        if index >= self.bolts.len() {
            return;
        }
        let speed = if shooter.kind == 1 { 305. } else { 365. };
        let delta = goal - shooter.pos;
        // Two iterations estimate time of flight. Heading is fixed at launch.
        let mut offset = delta;
        for _ in 0..2 {
            offset = delta + lead * (offset.len() / speed).min(1.65);
        }
        self.bolts[index] = EnemyBolt {
            pos: shooter.pos,
            vel: offset.norm() * speed,
            life: 2.1,
            damage,
            heavy: shooter.kind,
            guard: -1,
        };
        self.bolt_count += 1;
    }

    fn impact(&mut self, damage: f32) {
        if self.pivot > 0. || self.skill_active > 0. && matches!(self.model, 1 | 2) {
            return;
        }
        let model = self.model as usize;
        let shield_scale = (SHIELD[model] + 15. * self.gear[2] as f32) / 60.;
        let absorbed = (self.shield * shield_scale).min(damage);
        self.shield = (self.shield - absorbed / shield_scale).max(0.);
        if damage > absorbed {
            hull_damage(self, (damage - absorbed) * 100. / HULL[model]);
        }
        self.hurt = 1.;
        self.quiet = 3.7;
    }

    fn incoming(&mut self, previous: Vec, dt: f32) {
        let protect = self.order_active > 0. && self.order == 0;
        let screen = protect || self.formation == 1 && self.order_active <= 0.;
        // Cache ready pilots once, then only scan on threatening trajectories.
        let mut guards = [0usize; 256];
        let mut ready = 0;
        for i in 0..self.unit_count as usize {
            if self.units[i].kind != 2 || self.units[i].hp <= 0. {
                continue;
            }
            self.guard_cd[i] = (self.guard_cd[i] - dt).max(0.);
            if self.guard_cd[i] <= 0. && (screen || self.chip[i] == 2) {
                guards[ready] = i;
                ready += 1;
            }
        }
        let convoy = self.mission == 2 && self.units[0].kind == 4 && self.units[0].hp > 0.;
        let mut keep = 0;
        for j in 0..self.bolt_count as usize {
            let mut b = self.bolts[j];
            b.life -= dt;
            if b.life <= 0. {
                continue;
            }
            if b.guard < 0 {
                // Sweep both moving bodies. Only the first contact takes damage.
                let player = b.pos - previous;
                let relative = b.vel - (self.pos - previous) * (1. / dt);
                let ship = b.pos - self.units[0].pos;
                let vs_ship = b.vel - self.units[0].vel;
                let pilot_time = contact_time(player, relative, b.radius());
                let carrier_time = if convoy {
                    contact_time(ship, vs_ship, 24.)
                } else {
                    f32::INFINITY
                };
                let hit = pilot_time.min(carrier_time);
                if ready > 0 && hit < 0.32 {
                    let delta = if carrier_time < pilot_time {
                        ship
                    } else {
                        player
                    };
                    let range = if protect { 125. } else { 92. };
                    if delta.dot(delta) < range * range {
                        let mut nearest = 300. * 300.;
                        for &i in &guards[..ready] {
                            let d = self.units[i].pos - b.pos;
                            let distance = d.dot(d);
                            if self.guard_cd[i] == 0. && distance < nearest {
                                b.guard = i as i32;
                                nearest = distance;
                            }
                        }
                        if b.guard >= 0 {
                            let i = b.guard as usize;
                            self.guard_cd[i] = if self.chip[i] == 2 { 0.72 } else { 1.55 }
                                * if self.part[i] == 3 { 0.72 } else { 1. };
                            b.life = 0.16;
                        }
                    }
                }
                if b.guard < 0 {
                    if hit <= dt {
                        if carrier_time < pilot_time {
                            self.hit(0, b.damage);
                        } else {
                            self.impact(b.damage * 0.30);
                        }
                        continue;
                    }
                    b.pos = b.pos + b.vel * dt;
                }
            }
            self.bolts[keep] = b;
            keep += 1;
        }
        self.bolt_count = keep as i32;
    }

    fn fleet(&mut self, dt: f32) {
        let (right, up, forward) = self.basis();
        let mut wing = 0;
        let level = self.difficulty.clamp(0, 4) as usize;
        let focus = self.order_active > 0. && self.order == 1;
        let protect = self.order_active > 0. && self.order == 0;
        let screen = protect || self.formation == 1 && !focus;
        let lure = self.model == 3 && self.skill_active > 0.;
        for i in 0..self.unit_count as usize {
            let u = self.units[i];
            self.units[i].flash = u.flash.signum() * (u.flash.abs() - dt * 4.).max(0.);
            if u.hp <= 0. {
                continue;
            }
            let phase = i as f32 * 2.39;
            if self.stasis[i] > 0. && u.kind <= 1 {
                self.stasis[i] = (self.stasis[i] - dt).max(0.);
                self.units[i].pos = u.pos + u.vel * (dt * 0.16);
                continue;
            }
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
                    } else if lure {
                        self.decoy
                    } else if hidden {
                        self.contact
                    } else {
                        self.pos
                    };
                    if u.kind == 1 {
                        self.units[i].since_hit += dt;
                        let (delay, rate, cap) = if level == 4 {
                            (3.5, 12., 45.)
                        } else {
                            (5., 8., 35.)
                        };
                        if u.since_hit >= delay {
                            self.units[i].shield = (u.shield + rate * dt).min(cap);
                        }
                    }
                    let mut delta = goal - u.pos;
                    if level >= 2 && !bomber && !hidden && !lure {
                        delta = delta + self.vel * (0.08 * level as f32);
                    }
                    let dist = delta.len();
                    let heavy = u.kind == 1;
                    // Keep the existing escort timing so an unmodified ship
                    // still has time to protect the convoy on ECLIPSE.
                    let ace = level == 4 && self.mission != 2;
                    let speed = if heavy { 54. } else { 93. } * if ace { 1.15 } else { 1. };
                    let radial = delta.norm();
                    let side = v(-radial.z, 0., radial.x) * if i % 2 == 0 { 1. } else { -1. };
                    let mut lateral = if level > 0 && u.flash > 0.2 {
                        76.
                    } else {
                        [10., 29., 48., 55., 60.][level]
                    };
                    if ace {
                        lateral *= 1.16;
                    }
                    if dist > 480. {
                        lateral *= 0.5;
                    }
                    let period = (if heavy { 2.15 } else { 1.62 })
                        * if ace {
                            0.73
                        } else {
                            [1.28, 1., 0.92, 0.85, 0.79][level]
                        };
                    if dist < 515. && (bomber || !hidden) && beat(period) {
                        if self.units[i].flash <= 0. {
                            self.units[i].flash = -1.;
                            self.units[i].victim = if bomber { 0 } else { -1 };
                        }
                        let amount =
                            (if heavy { 14. } else { 7. }) * [0.75, 1., 1.12, 1.2, 1.3][level];
                        let velocity = if bomber {
                            self.units[0].vel
                        } else if lure {
                            self.decoy_vel
                        } else {
                            self.vel
                        };
                        let lead = if bomber {
                            1.
                        } else {
                            [0.35, 0.80, 0.92, 0.98, 1.][level]
                        };
                        self.launch_bolt(u, goal, velocity * lead, amount);
                    }
                    let offset = if level == 4 && self.heat > 76. {
                        70.
                    } else if level >= 3 && u.hp < 26. {
                        430.
                    } else if hidden && !bomber {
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
                    let role = self.chip[i].clamp(0, 4) as usize;
                    let part = self.part[i];
                    let frame = self.frame[i].clamp(0, 4) as usize;
                    let sign = if wing % 2 == 0 { -1. } else { 1. };
                    let row = wing / 2;
                    wing += 1;
                    let anchor = if self.mission == 2 && (screen || role == 2 || role == 3) {
                        self.units[0].pos
                    } else {
                        self.pos
                    };
                    let flank = self.formation == 2 && !screen && !focus && role <= 1;
                    let theta = phase + self.time * 0.59;
                    let mut home = if screen {
                        anchor
                            + (right * theta.cos() + up * theta.sin())
                                * (64. + (row % 5) as f32 * 12.)
                            + forward * (25. + (row / 5) as f32 * 8.)
                    } else {
                        anchor
                            + right * (sign * (42. + (row % 8) as f32 * 24.))
                            + up * (9. + (row as f32 * 2.4).sin() * 55.)
                            + forward * (19. - (row / 8) as f32 * 34.)
                    };
                    if self.target >= 0 && !screen && (flank || role == 1 || focus) {
                        let t = self.units[self.target as usize];
                        if t.kind <= 1 {
                            home = t.pos
                                + right * (sign * (65. + (row % 8) as f32 * 12.))
                                + up * (phase.sin() * 48.)
                                + forward * if flank { 85. } else { -90. };
                        }
                    }
                    let strength = IMPACT[frame] * if part == 2 { 1.45 } else { 1. };
                    let speed = SPEED[frame] / 229.
                        * if role == 1 { 213. } else { 184. }
                        * if part == 1 { 1.33 } else { 1. };
                    let period =
                        [0.93, 0.76, 1.2, 1.65, 1.45][role] * if part == 3 { 0.72 } else { 1. };
                    // Use accumulated local reload time so changing orders never
                    // grants extra shots by jumping to a different beat.
                    self.units[i].since_hit += dt
                        * if focus {
                            2.58
                        } else if screen {
                            0.65
                        } else {
                            1.
                        };
                    if self.units[i].since_hit >= period {
                        self.units[i].since_hit %= period;
                        let near = (u.pos - self.pos).len() < 200.;
                        if role == 3
                            && self.mission == 2
                            && self.units[0].hp > 0.
                            && self.units[0].hp < self.hp
                            && (u.pos - self.units[0].pos).len() < 230.
                        {
                            self.units[0].hp = (self.units[0].hp + 2.2 * strength).min(100.);
                        } else if role == 3 && near && self.hp > 0. && self.hp < 100. {
                            self.hp = (self.hp + 3. * strength).min(100.);
                        } else if role == 4 && near && (self.energy < 100. || self.heat > 5.) {
                            self.energy = (self.energy + 4.1 * strength).min(100.);
                            self.heat = (self.heat - 14.5 * strength).max(0.);
                        } else {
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
                                let rank = d - if !screen && j as i32 == self.target {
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
                                let base = [7., 8., 4.5, 3., 3.5][role];
                                self.hit(
                                    j,
                                    base * strength
                                        * (1. + self.gear[4] as f32 * 0.35)
                                        * if flank { 1.25 } else { 1. },
                                );
                                self.units[i].flash = -1.;
                            }
                        }
                    }
                    ((home - u.pos) * 3.4).limit(speed)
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
            unit.pos = u.pos + unit.vel * dt;
            if self.mission != 3 {
                unit.pos = unit.pos.limit(1330.);
            }
        }
    }

    fn port_factor(&self, port: usize) -> f32 {
        1. + self.port_tier[port] as f32 * 0.1
    }

    fn tick(&mut self, input: Input, dt: f32) {
        self.time += dt;
        for cooldown in [
            &mut self.recharge_delay,
            &mut self.dash_cd,
            &mut self.counter,
            &mut self.pivot_cd,
            &mut self.order_active,
            &mut self.order_cd,
            &mut self.skill_cd,
            &mut self.drive_cd,
            &mut self.warp_cd,
            &mut self.quiet,
            &mut self.fire_cd,
        ] {
            *cooldown = (*cooldown - dt).max(0.);
        }
        // Both the C module resolver and the Rust simulation pulse shot for
        // 100 ms. Integrate only the active fraction, even on a partial tick.
        let pulse = (self.shot * 0.1).min(dt);
        self.shot = (self.shot - 10. * dt).max(0.);
        self.hurt = (self.hurt - 3. * dt).max(0.);
        let priority = self.priority as usize;
        let previous = self.pos;
        self.fly(input, dt);
        self.incoming(previous, dt);
        if self.skill_active > 0. {
            let old = self.skill_active;
            self.skill_active = (old - dt).max(0.);
            if self.model == 3 {
                self.decoy = self.decoy + self.decoy_vel * dt;
            }
            if self.model == 4 && (old / 0.4).floor() > (self.skill_active / 0.4).floor() {
                for i in 0..self.unit_count as usize {
                    if self.units[i].kind <= 1 && (self.units[i].pos - self.pos).len() < 320. {
                        self.hit(i, 11. * self.power());
                    }
                }
            }
        }
        let coasting = (self.inertia != 0) != (self.realistic == 1);
        self.cold = (coasting
            && priority == 2
            && self.vel.len() < 35.
            && input.fire == 0
            && self.heat < 15.) as i32;
        let cooling = if self.fire_cd > 0.12 {
            67.
        } else {
            [29., 29., 42., 18.][priority]
        };
        self.heat = (self.heat - cooling * dt * (1. + self.gear[1] as f32 * 0.2)).max(0.);
        let previous_shield = self.shield;
        if self.quiet == 0. {
            self.shield = (self.shield + dt * self.port_factor(0) * [7., 3.5, 7., 12.][priority]).min(100.);
        }
        if self.cold == 0 {
            self.contact = self.pos;
        }
        // Thermal pumps draw more above 65 heat. Only actual shield
        // restoration costs energy. Core flight and basic attacks remain
        // available on the emergency bus when the reserve is spent.
        let pumps = (self.heat - 65.).clamp(0., 25.) * 0.1;
        let load = 9. * pulse + dt * pumps + (self.shield - previous_shield) * 0.35;
        let generation = if self.hyper == 0. && self.cold == 0 && self.recharge_delay == 0. {
            let rate = 5. + self.reactor as f32 * 2.;
            rate * dt * self.port_factor(2)
                * if input.boost != 0 || self.heat > 70. {
                    0.4
                } else {
                    1.
                }
        } else {
            0.
        };
        self.energy = (self.energy + generation - load).clamp(0., 100.);
        if input.fire != 0 {
            self.fire();
        }
        self.fleet(dt);
        if self.target < 0 || self.units[self.target as usize].hp <= 0. {
            self.select(false);
        }
        if self.hp <= 0. || self.mission == 2 && self.units[0].hp <= 0. {
            self.status = 2;
        } else if self.target < 0 && self.mission != 3 {
            self.status = 1;
        }
    }
}

fn new_game(model: i32, mission: i32) -> Game {
    // Game is only repr(C) integers and floats. All-zero is valid for each field.
    let mut g: Game = unsafe { std::mem::zeroed() };
    g.model = model.clamp(0, 4);
    g.difficulty = 1;
    g.mission = mission.clamp(0, 3);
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
    for i in 0..[6, 13, 11, 0][g.mission as usize] {
        let angle = i as f32 * 2.39;
        let spread = if i == 0 { 0. } else { 128. + i as f32 * 28. };
        let z = 302. + (i % 5) as f32 * 111. + (i / 5) as f32 * 158.;
        g.spawn(
            if i % 4 == 3 { 1 } else { 0 },
            v(angle.cos() * spread, angle.sin() * spread * 0.5, z),
        );
    }
    for s in [-1., 1.] {
        g.spawn(2, v(s * 42., 9., 19.));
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
pub extern "C" fn damage_unit(g: &mut Game, index: i32, amount: f32) {
    if index >= 0 && index < g.unit_count && index < 256 {
        g.hit(index as usize, amount);
    }
}

#[no_mangle]
pub extern "C" fn evade_window(g: &Game) -> f32 {
    if g.status != 0 || g.dash_cd > 0. || g.pivot != 0. || g.boost < 35. {
        return 0.;
    }
    g.imminent(0.62).map_or(0., |(_, t)| t)
}

#[no_mangle]
pub extern "C" fn step_game(g: &mut Game, input: Input, dt: f32) {
    if g.status != 0 || !dt.is_finite() || dt < 0. {
        return;
    }
    if g.target >= g.unit_count {
        g.select(false);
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
    let focal = if g.focal > 0. { g.focal } else { 730. };
    *x = 800. + delta.dot(right) * focal / *depth;
    *y = 450. - delta.dot(up) * focal / *depth;
    true
}

struct Drive {
    cost: i32,
    speed: f32,
    cooldown: f32,
}
fn drive_spec(drive: i32) -> Drive {
    match drive {
        1 => Drive {
            cost: 22,
            speed: 440.,
            cooldown: 4.,
        },
        2 => Drive {
            cost: 50,
            speed: 710.,
            cooldown: 9.,
        },
        _ => Drive {
            cost: 35,
            speed: 560.,
            cooldown: 6.,
        },
    }
}
#[no_mangle]
pub extern "C" fn ftl_cost(drive: i32) -> i32 {
    drive_spec(drive).cost
}

#[no_mangle]
pub extern "C" fn hull_damage(g: &mut Game, damage: f32) {
    let blocked = damage.max(0.).min(g.armor);
    g.armor -= blocked;
    if damage > blocked {
        g.hull_hits += 1;
        g.hp = (g.hp - (damage - blocked)).max(0.);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn salvage_depends_on_residual_damage_and_hostility() {
        let mut g = new_game(0, 1);
        g.difficulty = 1;
        for (i, (kind, damage, quality)) in
            [(0, 18., 2), (0, 65., 1), (0, 66., 0), (1, 20., 3), (1, 50., 2), (2, 20., 0)]
                .into_iter()
                .enumerate()
        {
            g.units[i].kind = kind;
            g.units[i].hp = 10.;
            g.units[i].shield = 0.;
            g.hit(i, damage);
            g.hit(i, 999.);
            assert_eq!(g.wreck[i], quality);
        }
    }

    #[test]
    fn ftl_profiles() {
        for (id, cost, cooldown) in [(0, 35., 6.), (1, 22., 4.), (2, 50., 9.)] {
            let mut g = new_game(0, 3);
            g.drive = id;
            act(&mut g, 4);
            for _ in 0..240 {
                step_game(&mut g, Input::default(), 0.25);
            }
            assert_eq!((g.energy, g.hyper, g.drive_cd), (100. - cost, 1., 0.));
            assert!(g.pos.len() > drive_spec(id).speed * 59.);
            act(&mut g, 4);
            assert_eq!((g.hyper, g.drive_cd), (0., cooldown));
            act(&mut g, 4);
            assert_eq!(g.hyper, 0.);
        }
    }
    #[test]
    fn plating_before_hull() {
        let mut g = new_game(0, 0);
        g.armor = 20.;
        hull_damage(&mut g, 12.);
        assert_eq!((g.hp, g.armor, g.hull_hits), (100., 8., 0));
        hull_damage(&mut g, 14.);
        assert_eq!((g.hp, g.armor, g.hull_hits), (94., 0., 1));
    }
    #[test]
    fn systems_and_wing() {
        let mut g = new_game(0, 0);
        let before = g.units[9].pos;
        act(&mut g, 6);
        assert!((g.units[9].pos - before - g.pos).len() < 0.01);
        act(&mut g, 6);
        assert!((g.units[9].pos - before).len() < 0.01);
        g.reactor = 3;
        g.energy = 40.;
        step_game(&mut g, Input::default(), 0.2);
        assert!((g.energy - 42.2).abs() < 0.01);
        g.units[6].shield = 0.;
        g.units[6].since_hit = 5.;
        step_game(&mut g, Input::default(), 0.2);
        assert!(g.units[6].shield > 1.);
    }

    #[test]
    fn reactor_load_accounts_for_active_time_and_actual_shield_gain() {
        for hz in [30, 60, 144, 240] {
            let mut g = new_game(0, 3);
            g.energy = 50.;
            g.shield = 99.;
            g.shot = 1.;
            for _ in 0..hz {
                step_game(&mut g, Input::default(), 1. / hz as f32);
            }
            assert_eq!(g.shield, 100.);
            // +5 passive, -0.9 for 100 ms of activity, -0.35 for one shield point.
            assert!((g.energy - 53.75).abs() < 0.005, "{hz} Hz: {}", g.energy);
        }
    }

    #[test]
    fn sustained_combat_uses_reserves_and_idle_recovers() {
        let mut g = new_game(0, 3);
        for _ in 0..10 {
            g.shot = 1.;
            g.heat = 95.;
            step_game(&mut g, Input::default(), 0.1);
        }
        // 40% generation under load, full pulse and peak cooling demand.
        assert!((g.energy - 90.5).abs() < 0.01);
        g.energy = 0.1;
        g.shot = 1.;
        g.recharge_delay = 0.5;
        step_game(&mut g, Input::default(), 0.1);
        assert_eq!(g.energy, 0.);
        for _ in 0..30 {
            step_game(&mut g, Input::default(), 0.1);
        }
        assert!(g.energy > 9.);
    }

    #[test]
    fn elite_resistance_applies_only_to_hostiles_on_eclipse() {
        for level in 0..=4 {
            let mut g = new_game(0, 1);
            g.difficulty = level;
            let wing = g.unit_count as usize - 1;
            g.hit(0, 50.);
            g.hit(wing, 50.);
            assert_eq!(g.units[0].hp, if level == 4 { 60. } else { 50. });
            assert_eq!(g.units[wing].hp, 50.);
        }
    }

    #[test]
    fn eclipse_heavies_rebuild_shields_earlier() {
        for level in 0..=4 {
            let mut g = new_game(0, 1);
            g.difficulty = level;
            g.units[3].shield = 0.;
            g.units[3].since_hit = 3.5;
            step_game(&mut g, Input::default(), 0.1);
            assert_eq!(g.units[3].shield > 1., level == 4);
            g.units[3].since_hit = 6.;
            g.units[3].shield = 34.9;
            step_game(&mut g, Input::default(), 0.1);
            assert_eq!(g.units[3].shield > 35., level == 4);
        }
    }

    #[test]
    fn rolled_view_and_strafe() {
        let mut g = new_game(0, 0);
        g.bank = std::f32::consts::FRAC_PI_2;
        let (r, u, _) = g.basis();
        assert!(r.y > 0.99 && u.x < -0.99);
        step_game(
            &mut g,
            Input {
                climb: 1.,
                ..Default::default()
            },
            0.1,
        );
        assert!(g.vel.x < -10.);
    }

    #[test]
    fn sorties() {
        let mut failures = 0;
        for mission in 0..3 {
            for model in 0..5 {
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

    fn threat(z: f32) -> EnemyBolt {
        EnemyBolt {
            pos: v(0., 0., z),
            vel: v(0., 0., -300.),
            guard: -1,
            life: 2.,
            damage: 10.,
            ..Default::default()
        }
    }

    #[test]
    fn timed_evade_has_one_reward_and_keeps_heat_locks() {
        for action in [12, 13] {
            let mut g = new_game(0, 1);
            g.vel = Vec::default();
            g.bolt_count = 3;
            g.bolts[..3].copy_from_slice(&[threat(68.), threat(14.), threat(35.)]);
            g.fire_cd = 1.24;
            assert!(evade_window(&g) > 0. && evade_window(&g) <= 0.2);
            act(&mut g, action);
            assert_eq!(evade_window(&g), 0.);
            assert_eq!((g.boost, g.counter, g.bolt_count), (80., 1.5, 2));
            assert_eq!((g.bolts[0].pos.z, g.bolts[1].pos.z), (68., 35.));
            act(&mut g, action);
            g.fire();
            assert_eq!(g.fire_cd, 1.24);
            assert_eq!(g.bolt_count, 2);
            g.bolt_count = 0;
            g.fire_cd = 0.;
            g.fire();
            assert_eq!(g.fire_cd, 0.070);
            g.fire_cd = 0.;
            g.heat = 99.;
            g.fire();
            assert_eq!(g.fire_cd, 1.24);
            for _ in 0..7 {
                step_game(&mut g, Input::default(), 0.25);
            }
            assert_eq!(g.counter, 0.);
            g.fire();
            assert_eq!(g.fire_cd, 0.105);
        }
    }

    #[test]
    fn evade_needs_a_real_threat() {
        for b in [
            threat(69.),
            threat(7.),
            threat(-30.),
            EnemyBolt {
                guard: 1,
                ..threat(14.)
            },
            EnemyBolt {
                life: 0.01,
                ..threat(50.)
            },
            EnemyBolt {
                pos: v(14., 0., 24.),
                ..threat(24.)
            },
        ] {
            let mut g = new_game(0, 1);
            g.vel = Vec::default();
            g.bolt_count = 1;
            g.bolts[0] = b;
            act(&mut g, 12);
            assert_eq!((g.boost, g.counter, g.bolt_count), (65., 0., 1));
        }
        let mut g = new_game(0, 2);
        g.vel = Vec::default();
        g.bolt_count = 1;
        g.bolts[0] = threat(65.);
        g.units[0].pos = v(0., 0., 33.);
        act(&mut g, 13);
        assert_eq!((g.boost, g.counter, g.bolt_count), (65., 0., 1));
    }

    #[test]
    fn port_upgrades() {
        for port in 0..3 {
            let mut g = new_game(0, 1);
            g.shield = if port == 0 { 0. } else { 100. };
            g.boost = 0.;
            g.energy = 0.;
            let mut upgraded = new_game(0, 1);
            upgraded.shield = g.shield;
            upgraded.boost = g.boost;
            upgraded.energy = g.energy;
            upgraded.port_tier[port] = 3;
            g.tick(Input::default(), 0.05);
            upgraded.tick(Input::default(), 0.05);
            let value = |s: &Game| [s.shield, s.boost, s.energy][port];
            assert!(value(&g) > 0.);
            assert!((value(&upgraded) - value(&g) * 1.3).abs() < 0.001);
        }
    }

    #[test]
    fn layout_projection_and_warp() {
        assert_eq!(std::mem::size_of::<Game>(), 25668);
        assert_eq!(std::mem::size_of::<Input>(), 44);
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
            assert_eq!(g.shield, 100.);
            assert_eq!(g.units[0].flash < 0., distance < 215.);
            assert_eq!(g.bolt_count > 0, distance < 215.);
            step_game(&mut g, Input::default(), 0.25);
            assert_eq!(g.shield < 100., distance < 215.);
        }
    }

    #[test]
    fn five_skills_and_maneuvers() {
        for model in 0..5 {
            let mut g = new_game(model, 1);
            g.heat = 72.;
            g.boost = 10.;
            let enemy = g.target as usize;
            g.units[enemy].pos = v(0., 0., 100.);
            act(&mut g, 9);
            assert!(g.skill_cd >= 8.);
            step_game(&mut g, Input::default(), 0.05);
            match model {
                0 => assert!(g.heat == 0. && g.boost == 100.),
                1 => assert!(g.vel.len() > 325.),
                2 => assert!(g.skill_active > 4.9),
                3 => assert!(g.decoy.x > 1.),
                _ => assert!(g.units[enemy].hp < 100.),
            }
        }
        let mut g = new_game(0, 1);
        act(&mut g, 11);
        for _ in 0..63 {
            step_game(&mut g, Input::default(), 1. / 120.);
        }
        assert!(g.basis().2.z < -0.99 && g.vel.z > 60.);
        act(&mut g, 13);
        assert!(g.vel.x < -250. && g.boost == 65.);
    }
    #[test]
    fn large_formation_and_support() {
        let mut g = new_game(0, 1);
        g.hp = 30.;
        g.energy = 10.;
        g.gear[4] = 1;
        for i in 0..120 {
            let j = g.unit_count as usize;
            g.spawn(2, v(0., 0., 10.));
            g.chip[j] = i % 5;
            g.part[j] = i % 4;
            g.frame[j] = i % 5;
            g.units[j].since_hit = 1.64;
        }
        act(&mut g, 10);
        step_game(&mut g, Input::default(), 0.1);
        assert!(g.order_active > 3. && g.order == 1);
        assert!(g.hp > 30. && g.energy > 15.);
        assert!(g.live().iter().all(|u| u.pos.len().is_finite()));
        let kills = g.kills;
        damage_unit(&mut g, -1, 1000.);
        damage_unit(&mut g, 256, 1000.);
        assert_eq!(g.kills, kills);
        let target = g.target;
        damage_unit(&mut g, target, 1000.);
        damage_unit(&mut g, target, 1000.);
        assert_eq!(g.kills, kills + 1);
    }

    #[test]
    fn defense_is_directional_and_has_a_reload() {
        let mut g = new_game(0, 1);
        let wing = g.unit_count as usize - 1;
        g.chip[wing] = 2;
        let mut shooter = g.units[0];
        shooter.pos = v(0., 0., 85.);
        for _ in 0..2 {
            g.launch_bolt(shooter, g.pos, Vec::default(), 7.);
        }
        g.incoming(g.pos, 0.01);
        assert_eq!(g.bolts[0].guard, wing as i32);
        assert_eq!(g.bolts[1].guard, -1);
        assert!(g.guard_cd[wing] > 0.);
        assert_eq!(g.shield, 100.);
        for _ in 0..28 {
            g.incoming(g.pos, 0.01);
        }
        assert!(g.shield < 100.);
        assert_eq!(g.bolt_count, 0);
        g.guard_cd[wing] = 0.;
        g.launch_bolt(shooter, v(220., 0., 85.), Vec::default(), 7.);
        g.incoming(g.pos, 0.01);
        assert_eq!(g.bolts[0].guard, -1);
        assert_eq!(g.guard_cd[wing], 0.);
    }

    #[test]
    fn straight_shots_can_be_dodged_and_do_not_tunnel() {
        let mut g = new_game(0, 1);
        let shooter = g.units[0];
        g.launch_bolt(shooter, g.pos, Vec::default(), 7.);
        for _ in 0..100 {
            let old = g.pos;
            g.pos.x += 0.65;
            g.incoming(old, 0.01);
        }
        assert_eq!(g.shield, 100.);
        assert!(g.bolts[0].pos.z < 0.);
        g.incoming(g.pos, 1.);
        assert_eq!(g.shield, 100.);
        g.launch_bolt(shooter, g.pos, Vec::default(), 7.);
        g.incoming(g.pos, 1.);
        assert!(g.shield < 100.);
    }

    #[test]
    fn focal_is_projection_only() {
        let mut g = new_game(1, 0);
        let (mut x, mut y, mut d) = (0., 0., 0.);
        let p = v(10., 20., 100.);
        assert!(project(&g, p, &mut x, &mut y, &mut d));
        assert_eq!((x, y, d), (873., 304., 100.));
        g.focal = 500.;
        assert!(project(&g, p, &mut x, &mut y, &mut d));
        assert_eq!((x, y, d), (850., 350., 100.));
    }
    #[test]
    fn newtonian_controls() {
        let mut g = new_game(0, 1);
        g.realistic = 1;
        g.vel = v(32., -7., 40.);
        let start = g.vel;
        let dt = 1. / 120.;
        for _ in 0..120 {
            g.fly(
                Input {
                    turn: 1.,
                    bank: 0.8,
                    ..Default::default()
                },
                dt,
            );
        }
        assert_eq!((g.vel - start).len(), 0.);
        assert!((g.pos - start).len() < 0.001);
        let yaw = g.yaw;
        for _ in 0..30 {
            g.fly(
                Input {
                    track: 1,
                    ..Default::default()
                },
                dt,
            );
        }
        assert!((g.yaw - yaw).abs() > 0.1);
        assert_eq!((g.vel - start).len(), 0.);
        for _ in 0..60 {
            g.fly(
                Input {
                    brake: 1,
                    ..Default::default()
                },
                dt,
            );
        }
        assert_eq!(g.vel.len(), 0.);
        g.bank = 0.;
        g.pitch = 0.;
        g.yaw = 0.;
        g.fly(
            Input {
                throttle: -1.,
                climb: 1.,
                strafe: -1.,
                ..Default::default()
            },
            dt,
        );
        assert!(g.vel.x < 0. && g.vel.y > 0. && g.vel.z < 0.);
        act(&mut g, 8);
        for _ in 0..3 {
            g.fly(Input::default(), dt);
        }
        assert_eq!(g.vel.len(), 0.);
        g.fly(
            Input {
                brake: 2,
                ..Default::default()
            },
            dt,
        );
        assert!(g.vel.z > 0.);
    }

    #[test]
    fn realistic_speed_and_assist() {
        for model in 0..5 {
            let mut g = new_game(model, 0);
            g.realistic = 1;
            let dt = 1. / 120.;
            for _ in 0..300 {
                g.fly(
                    Input {
                        boost: 1,
                        ..Default::default()
                    },
                    dt,
                );
            }
            let cap = SPEED[model as usize] * 1.3;
            assert!(g.vel.len() <= cap + 0.01 && g.vel.len() > 0.95 * cap);
            assert!(g.boost < 12.);
            g.pos = Vec::default();
            g.vel = Vec::default();
            act(&mut g, 4);
            for _ in 0..60 {
                g.fly(Input::default(), dt);
            }
            assert!(g.vel.z > 500.);
            let mut guided = new_game(model, 0);
            guided.realistic = 1;
            act(&mut guided, 2);
            for _ in 0..400 {
                step_game(&mut guided, Input::default(), dt);
            }
            assert!(guided.rescued >= 1);
        }
    }
}

// Compose local head pose with the rolled flight frame on a render-only copy.
#[no_mangle]
pub extern "C" fn deck_camera(g: &mut Game, x: f32, z: f32, yaw: f32, pitch: f32) {
    let (right, up, front) = g.basis();
    g.pos = g.pos + right * x + front * (z - 3.);
    let (s, c) = yaw.sin_cos();
    let (h, t) = pitch.sin_cos();
    let ray = (front * c + right * s) * t + up * h;
    let side = right * c - front * s;
    g.orient(ray, side);
}

#[test]
fn rolled_window_and_empty_sector() {
    let mut g = new_game(0, 3);
    for _ in 0..1200 {
        step_game(&mut g, Input::default(), 0.1);
    }
    assert_eq!(g.status, 0);
    g.yaw = -0.7;
    g.pitch = 0.36;
    g.bank = 1.13;
    let (r, u, f) = g.basis();
    let eye = g.pos + r * 2. - f * 4.;
    deck_camera(&mut g, 2., -1., std::f32::consts::FRAC_PI_2, 0.);
    let (side, up, ray) = g.basis();
    assert!((eye - g.pos).len() < 0.001);
    assert!(ray.dot(r) > 0.999 && side.dot(f) < -0.999 && up.dot(u) > 0.999);
}

#[test]
fn continuous_cockpit_turns() {
    use std::f32::consts::{FRAC_PI_2, TAU};
    for model in 0..5 {
        for (bank, turn, lift) in [(0., 0., 1.), (FRAC_PI_2, -1., 0.), (0.7, 0.6, -0.8)] {
            let mut g = new_game(model, 3);
            g.bank = bank;
            let (r, u, f) = g.basis();
            let dt = TAU / (360. * 2.35 * TURN[model as usize]);
            for i in 1..=720 {
                g.fly(
                    Input {
                        turn,
                        lift,
                        ..Default::default()
                    },
                    dt,
                );
                let (s, c) = (i as f32 * TAU / 360.).sin_cos();
                let (right, up, front) = g.basis();
                assert!((front - (f * c + (r * turn + u * lift) * s)).len() < 0.001);
                assert!((right * lift - up * turn - (r * lift - u * turn)).len() < 0.001);
            }
        }
    }
}
