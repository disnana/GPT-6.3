// The broken observatory. All predictions use the position at cast time.
pub const NAMES_A: [&str; 25] = [
    "零時の断頭台",
    "千年の振り子",
    "砂時計の砂葬",
    "逆巻く文字盤",
    "忘却の秒針",
    "鏡廊の迷子",
    "亡き双子の抱擁",
    "万華の市松",
    "虚像の跳馬",
    "天秤の審判",
    "歯車の顎",
    "三日月の食卓",
    "磔の星座",
    "時空の縫合",
    "三面鏡の牢",
    "葬列の鐘",
    "彗星の分裂",
    "輪廻の落日",
    "対消滅の鏡像",
    "運命の分岐",
    "銀河の渦潮",
    "折れた羅針盤",
    "反転する階段",
    "硝子の薔薇",
    "最後の一秒",
];
pub const HINTS_A: [&str; 25] = [
    "斜めに抜けて中心を離れろ",
    "振り子の弧の内へ",
    "くびれの横へ逃げろ",
    "針が過ぎた跡へ",
    "針を横切り軸を避けろ",
    "壁の切れ目を探せ",
    "二つの輪の外側へ",
    "赤の跡から青を避けろ",
    "跳躍先の間に立て",
    "沈んだ皿へ乗り移れ",
    "上下の歯の隙間へ",
    "月の欠けた側へ",
    "星の内側から外へ",
    "縫い目から横へ離れろ",
    "三角形の頂点を避けろ",
    "鐘の間に退避せよ",
    "分裂点から真下へ",
    "輪が消えたら外へ",
    "二列の上下に逃げろ",
    "分かれた道の内側へ",
    "渦の外まで駆け抜けろ",
    "方位の隙間を通れ",
    "階段を横に降りろ",
    "花弁の間を抜けろ",
    "最後まで中心で待つな",
];

fn patterns_a(id: i32, p: V) -> Vec<Mark> {
    use std::f32::consts::{PI, TAU};
    let mut marks = Vec::with_capacity(24);
    let mut hit = |x: f32, z: f32, r: f32, t: f32, k: i32| {
        // Clip instead of clamping. An edge must not stack an entire wave.
        if (-12.6..=12.6).contains(&x) && (-8.6..=10.6).contains(&z) {
            marks.push(Mark::new(x, z, r, t, k));
        }
    };
    let x = p.x.clamp(-8., 8.);
    let z = p.z.clamp(-4., 6.);
    let sides = [-1., 1.];
    match id {
        0 => {
            // Minute and hour axes fall separately, then the hub.
            for i in -4..=4 {
                if i != 0 {
                    hit(p.x, p.z + 2.6 * i as f32, 1.55, 1.05, 10);
                    hit(p.x + 2.6 * i as f32, p.z, 1.55, 1.66, 12);
                }
            }
            hit(p.x, p.z, 3.25, 2.26, 10);
        }
        1 => {
            // Pendulum with a heavier, slower turning point.
            for j in 0..=14 {
                let f = j as f32 / 14.;
                let a = -1.29 * (PI * f).cos();
                hit(
                    x + 7. * a.sin(),
                    z - 6. + 7. * a.cos(),
                    1.65,
                    0.94 + 1.56 * f,
                    12,
                );
            }
        }
        2 => {
            for i in -3..=3 {
                let f = i as f32;
                hit(x + f, z + f * 1.65, 1.35, 1.65 + f * 0.2, 10);
                if i != 0 {
                    hit(x - f, z + f * 1.65, 1.35, 1.65 + f * 0.2, 10);
                }
            }
            for j in -2..=2 {
                hit(x + 1.55 * j as f32, z + 5.8, 1.45, 2.56, 12);
            }
        }
        3 => {
            for i in 0..12 {
                let a = i as f32 * TAU / 12.;
                hit(
                    x - 4. * a.sin(),
                    z - 4. * a.cos(),
                    1.65,
                    0.94 + 0.12 * i as f32,
                    12,
                );
            }
            hit(x, z, 3., 1.58, 10);
        }
        4 => {
            for j in 0..4 {
                let a = j as f32 * PI * 0.25;
                for r in [-5., -2.5, 2.5, 5., 7.5] {
                    hit(
                        x + r * a.cos(),
                        z + r * a.sin(),
                        1.4,
                        1. + j as f32 * 0.48,
                        12,
                    );
                }
            }
            hit(x, z, 1.85, 1., 10);
        }
        5 => {
            for lane in -1..=1 {
                for i in -3..=3 {
                    if i != lane {
                        hit(
                            x + lane as f32 * 4.,
                            z + 2.8 * i as f32,
                            1.58,
                            1.68 + lane as f32 * 0.54,
                            12,
                        );
                    }
                }
            }
        }
        6 => {
            for side in sides {
                for i in 0..9 {
                    let a = TAU * i as f32 / 9.;
                    hit(
                        x + side * (3.4 - 3.4 * a.cos()),
                        z + 3.4 * a.sin(),
                        1.45,
                        1.24 + side * 0.32 + 0.19 * (i - 4_i32).abs() as f32,
                        12,
                    );
                }
            }
        }
        7 => {
            for i in -2..=2 {
                for j in -2..=1 {
                    let odd = (i + j) & 1 != 0;
                    hit(
                        x + 3.8 * i as f32,
                        z + 3.8 * j as f32,
                        2.28,
                        if odd { 2.22 } else { 1.24 },
                        if odd { 12 } else { 10 },
                    );
                }
            }
        }
        8 => {
            hit(p.x, p.z, 2.4, 1., 10);
            for a in sides {
                for b in sides {
                    hit(p.x + 2.6 * a, p.z + 5.2 * b, 2., 1.58, 12);
                    hit(p.x + 5.2 * a, p.z + 2.6 * b, 2., 2.28, 12);
                }
            }
        }
        9 => {
            for s in sides {
                hit(x + 4.4 * s, z + 2.2 * s, 3.45, 1.72 + s * 0.64, 12);
                for i in 1..=3 {
                    hit(
                        x + 1.5 * s * i as f32,
                        z - 0.75 * s * i as f32,
                        1.32,
                        1.7,
                        10,
                    );
                }
            }
            hit(x, z, 1.4, 1.7, 10);
        }
        10 => {
            for i in -4..=4 {
                let sign = if i & 1 == 0 { 1. } else { -1. };
                hit(x + 2.5 * i as f32, z + sign * 4., 1.8, 1.1, 12);
                hit(x + 2.5 * i as f32, z + sign * 1.2, 1.55, 1.95, 10);
            }
        }
        11 => {
            let s = if p.x > 0. { 1. } else { -1. };
            for i in -5..=5 {
                let a = i as f32 * 0.45;
                hit(
                    x + s * 4.7 * a.cos(),
                    z + 4.7 * a.sin(),
                    1.55,
                    1.1 + 0.19 * (i as i32).abs() as f32,
                    12,
                );
            }
            hit(x + s, z, 3.12, 2.49, 10);
        }
        12 => {
            for j in 0..5 {
                let a = TAU * j as f32 * 0.4;
                let b = a + TAU * 0.4;
                for i in 0..4 {
                    let u = i as f32 * 0.25;
                    hit(
                        x + 5. * ((1. - u) * a.sin() + u * b.sin()),
                        z - 5. * ((1. - u) * a.cos() + u * b.cos()),
                        1.37,
                        1. + j as f32 * 0.27,
                        12,
                    );
                }
            }
            hit(x, z, 2.2, 2.52, 10);
        }
        13 => {
            for j in -5..=5 {
                let f = j as f32;
                let dir = if j & 1 == 0 { 1. } else { -1. };
                hit(p.x + dir * 1.9, z + 1.8 * f, 1.9, 1.52 + f * 0.12, 12);
                hit(p.x, z + 1.8 * f, 1.25, 1.97 + f * 0.12, 10);
            }
        }
        14 => {
            for j in 0..3 {
                let a = j as f32 * TAU / 3.;
                for r in [5.6, 3.4, 1.2] {
                    hit(x + r * a.sin(), z - r * a.cos(), 1.52, 2.53 - r * 0.26, 12);
                }
                let b = a + PI / 3.;
                hit(x + 4.5 * b.sin(), z - 4.5 * b.cos(), 2., 2.55, 10);
            }
        }
        15 => {
            for j in -2..=2 {
                let f = j as f32;
                let t = 1.03 + 0.36 * f.abs();
                hit(x + 4.8 * f, p.z, 1.85, t, 12);
                for s in sides {
                    hit(x + 4.8 * f, p.z + 3.5 * s, 1.62, t + 0.58, 10);
                }
            }
        }
        16 => {
            for i in 0..4 {
                hit(x, z - 6. + 2. * i as f32, 1.6, 0.9 + 0.17 * i as f32, 10);
            }
            for s in sides {
                for j in 1..=5 {
                    let f = j as f32;
                    hit(x + s * 1.94 * f, z + 1.34 * f, 1.47, 1.46 + 0.21 * f, 12);
                }
            }
        }
        17 => {
            for j in 0..10 {
                let a = TAU * j as f32 / 10.;
                hit(x + 5. * a.sin(), z + 5. * a.cos(), 1.92, 1.06, 12);
                if j % 2 == 0 {
                    hit(x + 2.6 * a.sin(), z + 2.6 * a.cos(), 1.77, 1.62, 12);
                }
            }
            hit(x, z, 2.8, 2.35, 10);
        }
        18 => {
            for j in 1..=5 {
                let f = j as f32;
                hit(x - 2.4 * f, z - 1.6, 1.74, 2.06 - 0.22 * f, 12);
                hit(x + 2.4 * f, z + 1.6, 1.74, 2.06 - 0.22 * f, 10);
            }
            hit(x, z, 3.9, 2.42, 10);
        }
        19 => {
            for j in 0..4 {
                hit(x, z + 2.3 * j as f32, 1.65, 1.48 - 0.18 * j as f32, 10);
            }
            for s in sides {
                for j in 1..=5 {
                    let f = j as f32;
                    hit(x + s * 1.9 * f, z - f, 1.5, 1.5 + 0.19 * f, 12);
                }
            }
        }
        20 => {
            for i in 0..18 {
                let f = i as f32;
                let a = 0.61 * f;
                let r = 0.3 + f * 0.38;
                hit(x + r * a.cos(), z + r * a.sin(), 1.52, 0.91 + f * 0.094, 12);
            }
        }
        21 => {
            for i in 0..8 {
                let a = TAU * i as f32 / 8.;
                let r = if i % 2 == 0 { 6.6 } else { 3.2 };
                hit(
                    x + r * a.sin(),
                    z + r * a.cos(),
                    1.85,
                    if i % 2 == 0 { 1.2 } else { 2.3 },
                    12,
                );
            }
            hit(x, z, 2.45, 1.71, 10);
        }
        22 => {
            for j in -3..=3 {
                let f = j as f32;
                hit(x + f * 2.45, z + f * 2.45, 1.55, 1.5 + 0.17 * f, 10);
                hit(x + f * 2.45, z + (f + 1.) * 2.45, 1.55, 1.96 - 0.17 * f, 12);
            }
        }
        23 => {
            for i in 0..6 {
                let a = TAU * i as f32 / 6.;
                for j in 1..=3 {
                    let f = j as f32;
                    hit(
                        x + f * 2.26 * a.sin(),
                        z - f * 2.26 * a.cos(),
                        1.28,
                        0.88 + 0.46 * f,
                        12,
                    );
                }
            }
            hit(x, z, 1.62, 0.92, 10);
        }
        24 => {
            for j in 0..10 {
                let a = TAU * j as f32 / 10.;
                let r = if j % 2 == 0 { 4. } else { 6.8 };
                hit(
                    x + r * a.sin(),
                    z + r * a.cos(),
                    1.78,
                    1.82 - j as f32 * 0.1,
                    12,
                );
            }
            hit(x, z, 4.35, 2.55, 10);
        }
        _ => unreachable!(),
    }
    marks
}
