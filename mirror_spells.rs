// Distinct attack scripts share one collision/telegraph representation.
#[derive(Clone, Copy)]
struct Mark {
    a: V,
    b: V,
    r: f32,
    delay: f32,
    kind: i32,
}
impl Mark {
    fn new(x: f32, z: f32, r: f32, delay: f32, kind: i32) -> Self {
        Self::moving(v(x, z), v(x, z), r, delay, kind)
    }
    fn moving(a: V, b: V, r: f32, delay: f32, kind: i32) -> Self {
        Self {
            a,
            b,
            r,
            delay,
            kind,
        }
    }
}
include!("patterns_a.rs");
include!("patterns_b.rs");
include!("patterns_c.rs");
include!("patterns_d.rs");

fn script(id: i32, p: V) -> Vec<Mark> {
    match id {
        0..=24 => patterns_a(id, p),
        25..=49 => patterns_b(id - 25, p),
        50..=74 => patterns_c(id - 50, p),
        _ => patterns_d(id - 75, p),
    }
}
const TITLES: [[&str; 25]; 4] = [NAMES_A, NAMES_B, NAMES_C, NAMES_D];
const CLUES: [[&str; 25]; 4] = [HINTS_A, HINTS_B, HINTS_C, HINTS_D];
fn write_text(dst: &mut [u8; 96], src: &str) {
    dst.fill(0);
    if src.len() < dst.len() {
        dst[..src.len()].copy_from_slice(src.as_bytes());
    }
}
impl Game {
    fn draw_spell(&mut self) -> i32 {
        if self.left == 0 {
            for j in 0..100 {
                self.deck[j] = j as u8;
            }
            for j in (1..100).rev() {
                let k = self.rand(j as u32 + 1) as usize;
                self.deck.swap(j, k);
            }
            if self.deck[99] as i32 + 1 == self.last_spell {
                self.deck.swap(0, 99);
            }
            self.left = 100;
        }
        self.left -= 1;
        let id = self.deck[self.left as usize] as i32;
        self.last_spell = id + 1;
        id
    }
    fn cast(&mut self, origin: V) {
        let id = if self.practice > 0 {
            self.practice - 1
        } else {
            self.draw_spell()
        };
        let (a, b) = (id as usize / 25, id as usize % 25);
        write_text(&mut self.title, TITLES[a][b]);
        write_text(&mut self.hint, CLUES[a][b]);
        self.spell = id + 1;

        self.timer = 0.;
        for m in script(id, self.hero.p) {
            self.timer = self.timer.max(m.delay);
            if m.kind == 29 {
                self.dash = 0.;
            }
            self.fx(m.kind, m.a, m.b, m.r, m.delay);
        }
        // Some incantations also judge the player's behaviour at the final bell.
        self.source = origin;
        self.anchor = self.hero.p;
        self.met = 0;
        self.condition = match self.spell {
            2 => 1,
            5 => 2,
            9 => 3,
            15 => 4,
            19 => 5,
            25 => 6,
            28 => 7,
            35 => 8,
            42 => 9,
            47 => 10,
            82 => 11,
            100 => 12,
            _ => 0,
        };
        if self.condition != 0 {
            self.timer = self.timer.max(2.55);
        }
        match self.condition {
            6 => self.dash = 0.,
            7 => self.grace = 0.,
            9 => self.blast = 0.,
            _ => (),
        }
        self.span = self.timer;
        self.fx(25 + id % 3, origin, self.hero.p, 3., self.timer);
        self.emit(8);
    }
    fn ritual_input(&mut self, i: Input) {
        let p = self.hero.p;
        let mut dir = i.movement.unit();
        if dir.x == 0. && dir.z == 0. {
            let reach = match self.hero.kind {
                7 => 3.65,
                8 => 11.,
                _ => 4.8,
            };
            let q = if i.autoaim != 0 {
                self.aim(p, reach).map(|n| self.pos(n)).unwrap_or(i.aim)
            } else {
                i.aim
            };
            dir = p.towards(q);
        }
        let end = p.add(dir, 4.6).bound();
        let dir = p.towards(end);
        for j in 0..72 {
            let e = self.fx[j];
            if e.life <= 0. {
                continue;
            }
            let solved = match e.kind {
                29 if i.dash != 0 && self.dash <= 0. => {
                    let t = ((e.a.x - p.x) * dir.x + (e.a.z - p.z) * dir.z).clamp(0., p.dist(end));
                    p.add(dir, t).dist(e.a) <= e.radius
                }
                30 => (i.attack != 0 || i.spell != 0) && i.aim.dist(e.a) <= e.radius,
                _ => false,
            };
            if solved {
                self.fx[j].life = 0.;
                self.solve(e.a);
            }
        }
    }
    fn solve(&mut self, p: V) {
        self.mana = (self.mana + 15.).min(100.);
        self.fx(11, p, p, 2., 0.65);
        self.emit(25);
    }
}

impl Game {
    fn penalty(&mut self) {
        self.hero.hurt(16. + self.stage as f32 * 2.);
        self.fx(13, self.hero.p, self.hero.p, 2., 0.5);
        self.emit(7);
    }
    fn update_condition(&mut self, i: Input) {
        let p = self.hero.p;
        let aim = p.towards(i.aim);
        let target = p.towards(self.source);
        let dot = aim.x * target.x + aim.z * target.z;
        let done = self.met != 0;
        self.met = match self.condition {
            1 => i.movement.dist(v(0., 0.)) == 0. && i.dash == 0,
            2 => i.movement.dist(v(0., 0.)) > 0.,
            3 => dot < 0.,
            4 => i.aim.dist(self.source) < 2.5,
            5 => p.dist(self.anchor) > 6.,
            6 => done || (self.timer <= 0.38 && i.dash != 0 && self.dash <= 0.),
            7 => self.fx[..72]
                .iter()
                .any(|e| e.kind == 20 && e.life > 0. && e.a.dist(p) < e.radius),
            8 => !matches!(
                (i.attack, i.spell, i.ult, i.smite),
                (1, _, _, _) | (_, 1, _, _) | (_, _, 1, _) | (_, _, _, 1)
            ),
            9 => done || (i.spell != 0 && self.blast <= 0. && i.aim.dist(self.source) < 3.),
            10 => i.aim.dist(self.core.p) < 2.,
            11 => p.x * self.anchor.x <= 0. && p.x.abs() > 1.,
            12 => p.dist(self.anchor) < 2.5,
            _ => false,
        } as i32;
    }
}
