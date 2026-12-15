// Procession of the broken clock. Keep each choreography in cast-time
// coordinates; only kind 33 may retarget after the cast.
pub const NAMES_D: [&str; 25] = [
    "天門の行進",
    "十二の棺",
    "光輪放射",
    "逆流運河",
    "誘蛾の燈",
    "猟犬と十字架",
    "断頭鋏",
    "砂時計の喉",
    "彗星の尾",
    "水鏡の渦",
    "葬列の回廊",
    "三世の影",
    "縫い合う空",
    "双方向の審判",
    "星突きの杖",
    "巡礼者の錨",
    "渡し守の試練",
    "日蝕の双眸",
    "荊の発芽",
    "吊り鐘の雨",
    "三角の輪廻",
    "欠けた天球儀",
    "四隅の告解",
    "瞳孔散大",
    "終末の大脱走",
];
pub const HINTS_D: [&str; 25] = [
    "壁の切れ目へ移動",
    "輪が閉じる前に外へ",
    "扇の隙間を抜けろ",
    "流れの間に立て",
    "光を誘い赤円から離れろ",
    "斜めに逃げて追跡を切れ",
    "鋏の外へ横移動",
    "中央の細道に入れ",
    "彗星の軌道から離れろ",
    "渦の中心を避け外周へ",
    "回廊の出口で横に避けろ",
    "追跡を引きつけて切り返せ",
    "縫い目の奥へ抜けろ",
    "片方の壁をすり抜けろ",
    "大玉の通り道を空けろ",
    "追跡を裏に回せ",
    "列ごとに止まって渡れ",
    "影が重なる前に上下へ",
    "芽から斜めに離れろ",
    "落下点の間へ移れ",
    "三角の頂点から離れろ",
    "回る輪の内側へ",
    "四隅を避けて走れ",
    "中心に入り爆発前に出ろ",
    "最後の波を回避で抜けろ",
];

fn patterns_d(id: i32, p: V) -> Vec<Mark> {
    let mut m = Vec::with_capacity(20);
    let clamp = |q: V| v(q.x.clamp(-12., 12.), q.z.clamp(-8., 10.));
    let c = v(p.x.clamp(-5., 5.), p.z.clamp(-2., 4.));
    let o = v(0., 1.);
    let polar = |q: V, j: f32, n: f32, r: f32| {
        let a = std::f32::consts::TAU * j / n;
        q.add(v(a.cos(), a.sin()), r)
    };
    let fly = |a: V, b: V, r: f32, t: f32, k: i32| Mark::moving(clamp(a), clamp(b), r, t, k);
    let disk = |a: V, r: f32, t: f32, k: i32| {
        let a = clamp(a);
        Mark::new(a.x, a.z, r, t, k)
    };
    let sides = [-1., 1.];
    match id {
        0 => {
            // Gate drifts sideways towards the hero's half.
            let gap = if p.x > 0. { 1 } else { -1 };
            for j in -6..=6 {
                if j != gap && j != gap * 2 {
                    let x = j as f32 * 2.;
                    m.push(fly(v(x, -8.), v(x + gap as f32 * 2., 10.), 1.08, 2.55, 31));
                }
            }
        }
        1 => {
            for j in 0..12 {
                let a = j as f32;
                m.push(fly(polar(c, a, 12., 8.), c, 1.1, 2.35, 31));
            }
        }
        2 => {
            let root = v(0., -8.);
            for j in -4..=4 {
                let x = j as f32 * 3.;
                m.push(fly(root, v(x, 10. - x.abs() * 0.45), 0.74, 2.25, 31));
            }
            m.push(disk(root, 2.6, 1.2, 10));
        }
        3 => {
            for j in -2..=2 {
                let z = 1. + 4. * j as f32;
                let s = if j % 2 == 0 { 1. } else { -1. };
                for x in [12., 6., 0.] {
                    m.push(fly(v(s * x, z), v(s * (x - 12.), z), 1.18, 2.35, 31));
                }
            }
        }
        4 => {
            m.push(fly(p, p, 2.9, 2.55, 33));
            for j in 0..6 {
                let a = j as f32;
                m.push(fly(
                    polar(c, a, 6., 10.),
                    polar(c, a, 6., 4.),
                    1.8,
                    1.45,
                    32,
                ));
            }
        }
        5 => {
            for s in sides {
                m.push(fly(v(c.x + s * 6., c.z), p, 2.45, 2.55, 33));
                for i in 0..3 {
                    let d = s * (3. + i as f32 * 2.8);
                    m.push(disk(v(c.x + d, c.z), 1.45, 1.45, 12));
                    m.push(disk(v(c.x, c.z + d), 1.45, 1.45, 12));
                }
            }
        }
        6 => {
            for s in sides {
                for j in 1..=8 {
                    let u = j as f32 / 8.;
                    let z = c.z - 7. + 14. * u;
                    m.push(fly(
                        v(c.x + s * u * 9., z),
                        v(c.x - s * u * 2., z),
                        1.,
                        2.1,
                        31,
                    ));
                }
            }
        }
        7 => {
            for s in sides {
                for j in -3..=3 {
                    let z = 1. + j as f32 * 2.7;
                    let w = 2.9 + (j as f32).abs() * 1.5;
                    m.push(fly(v(s * 12., z), v(s * w, z), 1.55, 2.45, 31));
                }
            }
            for s in sides {
                m.push(disk(v(s * 8., 1.), 4.4, 2.55, 10));
            }
        }
        8 => {
            for i in 0..8 {
                let f = i as f32 / 7.;
                let q = v(-11. + 22. * f, c.z - 5. + 10. * f);
                m.push(fly(v(-12., c.z - 6.), q, 1.65, 1. + 1.45 * f, 32));
            }
            m.push(fly(v(-11., c.z - 5.), v(11., c.z + 5.), 1.5, 2.1, 31));
        }
        9 => {
            m.push(disk(c, 3.3, 1.95, 12));
            for j in 0..9 {
                let a = j as f32;
                m.push(fly(
                    polar(c, a, 9., 7.),
                    polar(c, a + 2., 9., 3.),
                    0.98,
                    2.15,
                    31,
                ));
            }
        }
        10 => {
            for s in sides {
                for j in 0..6 {
                    let x = c.x + s * 3.;
                    let z = 10. - j as f32 * 2.65;
                    m.push(fly(v(x, z), v(x, z - 4.), 1.4, 2.5, 31));
                }
            }
            m.push(fly(v(c.x, 10.), v(c.x, -8.), 1.24, 2.4, 31));
            m.push(disk(v(c.x, -7.), 2.8, 2.6, 10));
        }
        11 => {
            for (i, t) in [1.2, 1.88, 2.58].into_iter().enumerate() {
                let a = polar(p, i as f32, 3., 2.);
                m.push(fly(a, p, 2.5, t, 33));
            }
        }
        12 => {
            for i in 0..7 {
                let z = 10. - i as f32 * 3.;
                for s in sides {
                    m.push(fly(
                        v(s * 12., z),
                        v(c.x, z),
                        1.59,
                        1. + i as f32 * 0.25,
                        32,
                    ));
                }
            }
        }
        13 => {
            for s in sides {
                for j in -4..=4 {
                    let x = j as f32 * 2.9;
                    if x * s > 8. {
                        continue;
                    }
                    m.push(fly(
                        v(x, 1. + s * 9.),
                        v(x, 1. - s * 9.),
                        1.51,
                        if s > 0. { 2.6 } else { 1.95 },
                        31,
                    ));
                }
            }
        }
        14 => {
            let a = v(-12., -7.);
            let b = v(12., 9.);
            m.push(fly(a, b, 2.35, 2.45, 31));
            for j in 0..5 {
                let q = v(-6. + j as f32 * 3., -3. + j as f32 * 2.);
                m.push(disk(q, 2.1, 1.15 + j as f32 * 0.36, 12));
            }
            m.push(fly(b, v(-9., 8.), 1.45, 2.25, 31));
        }
        15 => {
            m.push(fly(p, p, 3.25, 2.6, 33));
            for s in sides {
                for i in 0..4 {
                    let x = c.x + s * (2. + 2.6 * i as f32);
                    m.push(fly(v(x, -8.), v(x, c.z + 2.), 1.35, 2., 32));
                }
            }
            m.push(disk(c, 2.1, 1.1, 10));
        }
        16 => {
            for j in 0..4 {
                let s = if j % 2 == 0 { 1. } else { -1. };
                let z = -5. + 4. * j as f32;
                for i in 0..4 {
                    let x = s * (-12. + 3. * i as f32);
                    m.push(fly(
                        v(x, z),
                        v(x + s * 14., z),
                        1.34,
                        1.65 + 0.29 * j as f32,
                        31,
                    ));
                }
            }
        }
        17 => {
            for s in sides {
                m.push(fly(v(s * 12., c.z), v(-s * 8., c.z), 3.2, 2.45, 31));
                m.push(fly(v(s * 8., c.z), c, 2.75, 1.45, 32));
            }
        }
        18 => {
            m.push(disk(c, 2.4, 1., 10));
            for j in 0..4 {
                let a = j as f32;
                m.push(fly(c, polar(c, a, 4., 11.), 1.55, 2.05, 31));
                for s in sides {
                    m.push(fly(c, polar(c, a + s * 0.25, 4., 7.), 1.42, 2.55, 32));
                }
            }
        }
        19 => {
            for i in 0..5 {
                let x = -10. + i as f32 * 5.;
                for j in 0..3 {
                    let q = v(x, -5. + 6. * j as f32);
                    m.push(fly(
                        v(-x, -8.),
                        q,
                        2.05,
                        1.1 + 0.45 * j as f32 + 0.25 * (i % 2) as f32,
                        32,
                    ));
                }
            }
        }
        20 => {
            for j in 0..3 {
                let a = j as f32;
                let b = polar(c, a, 3., 6.);
                let d = polar(c, a + 1., 3., 6.);
                m.push(fly(b, d, 1.5, 2.3, 31));
                m.push(disk(d, 2.7, 2.45, 12));
                m.push(fly(b, c, 1.75, 1.3, 32));
            }
        }
        21 => {
            for j in 0..13 {
                let a = j as f32;
                m.push(fly(
                    polar(o, a, 15., 9.),
                    polar(o, a + 3., 15., 9.),
                    1.84,
                    2.55,
                    31,
                ));
            }
        }
        22 => {
            for s in sides {
                for h in sides {
                    let q = v(s * 10., 1. + h * 7.);
                    m.push(fly(o, q, 3.85, 2.2, 32));
                    m.push(fly(q, p, 2.5, 2.55, 33));
                }
            }
            m.push(disk(o, 3., 1.45, 10));
        }
        23 => {
            for j in 0..12 {
                let a = j as f32;
                m.push(fly(
                    polar(c, a, 12., 3.),
                    polar(c, a, 12., 9.),
                    1.56,
                    1.85,
                    31,
                ));
            }
            m.push(disk(c, 3.65, 2.55, 10));
        }
        24 => {
            for j in -4..=4 {
                let x = j as f32 * 3.;
                m.push(fly(v(x, -8.), v(x, 10.), 1.6, 2.55, 31));
                m.push(fly(v(x, 10.), v(x, 6.), 1.85, 1.16, 32));
            }
            m.push(fly(p, p, 2.8, 2.4, 33));
        }
        _ => unreachable!(),
    }
    m
}
