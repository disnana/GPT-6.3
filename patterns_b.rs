// Coordinates are relative to the victim at cast time. Positive z always
// points toward the roomier end of the nave. Clip instead of stacking at walls.
pub const NAMES_B: [&str; 25] = [
    "煉獄の二枚舌",
    "灰の棺",
    "虚飾の聖杯",
    "熾火の跳び石",
    "鏡獣の顎",
    "背信の祭壇",
    "魔喰いの砂漏",
    "焼印の巡礼",
    "深淵の蛭",
    "偽りの退路",
    "灰燼の分水嶺",
    "忘却の梯子",
    "逆巻く香炉",
    "飢えた天秤",
    "双頭の猟犬",
    "無明の織機",
    "密葬の鐘",
    "蠍の口づけ",
    "劫火の鍵穴",
    "灰かぶりの玉座",
    "供物の河",
    "血染めの封蝋",
    "焔の葡萄房",
    "零時の告解",
    "背徳の大聖堂",
];
pub const HINTS_B: [&str; 25] = [
    "二股の炎の間を進め",
    "炎の壁は角から抜ける",
    "中央の一撃後に戻れ",
    "燃える列の横を走れ",
    "牙が閉じる前に縦へ",
    "十字の斜めへ逃げる",
    "くびれの着弾後に横断",
    "足元が燃えたら横へ",
    "吸収の尾を横切るな",
    "左右の罠を避けて縦へ",
    "炎の分岐より先に横へ",
    "横木の間で待て",
    "渦の外側に抜ける",
    "大円の後に小円が来る",
    "猟犬の背後へ回れ",
    "千鳥に空く隙間を使え",
    "鐘が鳴る前に輪の外へ",
    "尾の先端を避けて横へ",
    "鍵穴の内側で芯を外せ",
    "王座の両脇へ抜ける",
    "流れの対岸へ渡れ",
    "印の外へ走り続ける",
    "小さな実の間を抜ける",
    "最初の青の跡へ逃げる",
    "柱の間を縦に走れ",
];

fn patterns_b(id: i32, p: V) -> Vec<Mark> {
    let mut out = Vec::with_capacity(24);
    let p = v(p.x.clamp(-12., 12.), p.z.clamp(-8., 10.));
    let side = if p.x > 0. { -1. } else { 1. };
    let depth = if p.z > 1. { -1. } else { 1. };
    let mut at = |x: f32, z: f32, r: f32, t: f32, k: i32| {
        let x = p.x + x * side;
        let z = p.z + z * depth;
        if x.abs() <= 12. && (-8.0..=10.).contains(&z) {
            out.push(Mark::new(x, z, r, t, k));
        }
    };
    let edges = [-1., 1.];
    match id {
        0 => {
            // Split fire jets, followed by a delayed explosion at the fork.
            at(0., 0., 2.3, 1.25, 10);
            for s in edges {
                for i in 1..=5 {
                    let a = i as f32;
                    at(s * (1.6 + a * 0.7), a * 1.7, 1.55, 0.9 + a * 0.24, 21);
                }
            }
            at(0., -3., 2.6, 2.4, 18);
        }
        1 => {
            for s in edges {
                for i in -1..=1 {
                    at(4.7 * s, i as f32 * 2., 1.3, 1., 21);
                    at(i as f32 * 2., 4.7 * s, 1.3, 1.35, 21);
                }
            }
            at(0., 0., 4.5, 2.45, 18);
        }
        2 => {
            at(0., 0., 2.6, 0.95, 10);
            for i in 0..8 {
                let a = i as f32 * std::f32::consts::FRAC_PI_4;
                at(4.4 * a.cos(), 4.4 * a.sin(), 2.35, 1.9, 18);
            }
        }
        3 => {
            for i in 0..=6 {
                let a = i as f32;
                at(0., a * 1.5, 1.1, 0.95 + a * 0.21, 21);
                at(
                    if i % 2 == 0 { 4. } else { -4. },
                    a * 1.5,
                    1.55,
                    1.25 + a * 0.21,
                    12,
                );
            }
        }
        4 => {
            for s in edges {
                for i in 0..=3 {
                    let a = i as f32;
                    at(s * (8. - 2. * a), 0., 1.85, 0.9 + a * 0.39, 18);
                    at(s * (8. - 2. * a), s * 2.5, 1.15, 1.1 + a * 0.39, 21);
                }
            }
            at(0., 0., 2., 2.55, 10);
        }
        5 => {
            at(0., 0., 2., 1.1, 21);
            for s in edges {
                for i in 1..=4 {
                    let a = i as f32;
                    at(2.4 * a * s, 0., 1.55, 1.1 + a * 0.16, 12);
                    at(0., 2.4 * a * s, 1.55, 1.75 + a * 0.16, 18);
                }
            }
        }
        6 => {
            for s in edges {
                for d in edges {
                    for i in 1..=3 {
                        let a = i as f32;
                        at(a * s, 2. * a * d, 1.45, 1.15 + a * 0.4, 18);
                    }
                }
            }
            at(0., 0., 1.85, 1.1, 10);
        }
        7 => {
            for i in 0..=7 {
                let a = i as f32;
                at(
                    if i % 2 == 0 { 0. } else { 1.5 },
                    a * 1.35,
                    1.55,
                    1. + a * 0.19,
                    21,
                );
            }
            at(-3., 0., 2.1, 1.65, 12);
            at(4.5, 1.35, 2.1, 2., 12);
        }
        8 => {
            at(0., 0., 3.4, 1.65, 10);
            for i in 0..=9 {
                let a = i as f32;
                at(
                    3.1 + a * 0.95,
                    2.8 * (a * 0.76).sin(),
                    1.55,
                    2.5 - a * 0.17,
                    18,
                );
            }
        }
        9 => {
            at(0., 0., 2., 0.95, 10);
            for s in edges {
                at(4.6 * s, 0., 2.75, 1.55, 21);
                at(9. * s, 0., 2.7, 2.25, 18);
            }
        }
        10 => {
            for i in -2..=2 {
                at(0., i as f32 * 1.75, 1.45, 1.3 + i as f32 * 0.18, 21);
            }
            for s in edges {
                for i in 1..=4 {
                    let a = i as f32;
                    at(s * a * 1.7, 3.5 + a, 1.6, 1.65 + a * 0.2, 18);
                }
            }
        }
        11 => {
            for i in 0..4 {
                for j in -2i32..=2 {
                    at(
                        j as f32 * 2.6,
                        i as f32 * 3.,
                        1.35,
                        1. + i as f32 * 0.45,
                        if j.abs() == 2 { 21 } else { 18 },
                    );
                }
            }
        }
        12 => {
            for i in 0..=15 {
                let a = i as f32;
                let r = a * 0.4;
                at(
                    r * (a * 0.67).cos(),
                    r * (a * 0.67).sin(),
                    1.55,
                    1. + a * 0.1,
                    if i % 3 == 0 { 21 } else { 10 },
                );
            }
        }
        13 => {
            at(0., 0., 3.65, 1.3, 18);
            at(8., 0., 2.7, 1.6, 18);
            for i in 0..=4 {
                at(i as f32 * 2., 0., 1.2, 2.15, 21);
            }
        }
        14 => {
            for s in edges {
                for i in 0..=5 {
                    let a = i as f32;
                    at(
                        s * (6. - 1.2 * a),
                        6. - a * 1.7,
                        1.65,
                        0.95 + a * 0.27,
                        if i == 5 { 21 } else { 12 },
                    );
                }
            }
            at(0., 0., 2., 2.5, 18);
        }
        15 => {
            for i in 0..=3 {
                for j in -2..=3 {
                    if j == i % 2 + 1 {
                        continue;
                    }
                    at(
                        j as f32 * 2.8,
                        i as f32 * 2.7,
                        1.5,
                        1.15 + i as f32 * 0.41,
                        if i % 2 == 0 { 21 } else { 10 },
                    );
                }
            }
        }
        16 => {
            for i in 0..=5 {
                let a = i as f32;
                for s in edges {
                    at(s * (2. + a * 0.6), a * 1.4, 1.4, 1. + a * 0.21, 21);
                }
            }
            at(0., 0., 2.1, 1.35, 12);
            at(0., 5., 3.65, 2.5, 18);
        }
        17 => {
            for s in edges {
                at(3.5 * s, 3., 2.2, 1.3, 12);
                at(5. * s, 5., 1.6, 1., 21);
            }
            for i in 0..=6 {
                let a = i as f32 * 0.51;
                at(
                    5. * a.sin(),
                    -3. - 2. * a.cos(),
                    1.45,
                    1.2 + i as f32 * 0.16,
                    18,
                );
            }
            at(0., 0., 2.7, 2.55, 21);
        }
        18 => {
            for i in 0..11 {
                let a = i as f32 * std::f32::consts::TAU / 12.;
                at(3.65 * a.cos(), 3.65 * a.sin(), 1.5, 1.15, 21);
            }
            at(0., 0., 1.25, 2.45, 18);
            for i in 1..=3 {
                at(3.65 + 2. * i as f32, 0., 1.9, 1.5 + i as f32 * 0.3, 12);
            }
        }
        19 => {
            for i in -3..=3 {
                at(i as f32 * 2., -2.5, 1.4, 1., 21);
            }
            at(0., 0., 3.2, 1.6, 18);
            for i in 1..=3 {
                at(0., i as f32 * 2.6, 2., 1.6 + i as f32 * 0.3, 10);
            }
        }
        20 => {
            for i in -4..=6 {
                let a = i as f32;
                at(a * 2., a * 0.48, 1.35, 1.6 + a * 0.14, 18);
                at(a * 2., a * 0.48 + 3., 1.35, 1.9 - a * 0.1, 12);
            }
        }
        21 => {
            for i in 0..=3 {
                at(
                    0.,
                    0.,
                    1.65 + 1.5 * i as f32,
                    0.95 + i as f32 * 0.54,
                    if i == 3 { 18 } else { 10 },
                );
            }
        }
        22 => {
            for i in 0..=3 {
                for j in 0..=i {
                    at(
                        (j as f32 - i as f32 * 0.5) * 3.4,
                        2.4 * i as f32,
                        1.25,
                        1.25 + i as f32 * 0.39,
                        if i == j { 21 } else { 18 },
                    );
                }
            }
        }
        23 => {
            at(0., 4., 2.25, 0.95, 12);
            at(0., 0., 2.85, 1.75, 18);
            for s in edges {
                at(s * 4., 2., 2.1, 1.9, 21);
            }
            at(0., -4., 2.7, 2.15, 10);
        }
        24 => {
            for j in -1..=2 {
                for i in 0..=3 {
                    at(
                        j as f32 * 4.6,
                        i as f32 * 2.7,
                        1.6,
                        1.1 + 0.36 * i as f32,
                        if i % 2 == 0 { 21 } else { 18 },
                    );
                }
            }
            at(0., 0., 2., 2.55, 12);
        }
        _ => unreachable!(),
    }
    out
}
