use std::time::Instant;

const STEPS: usize = 480;
const DT: f64 = 1.0 / 120.0;

fn run_batch(n: usize) {
    let mut pos = Vec::with_capacity(n);
    let mut home = Vec::with_capacity(n);
    let mut speed = Vec::with_capacity(n);
    for i in 0..n {
        let [x, y, z] = [(i*17%111) as f32-55., (i*23%71) as f32-35., (i*11%63) as f32-45.];
        home.push([x, y, z]);
        pos.push([x+((i%200) as f32-100.), y+24., z+60.]);
        speed.push(if i%3 != 0 { 184f32 } else { 213f32 });
    }
    let start = Instant::now();
    for step in 0..STEPS {
        let t = step as f64 * DT;
        let anchor = [(110.*(t*1.6).sin()) as f32, (20.*t.cos()) as f32, (-68.*t) as f32];
        for i in 0..n {
            let j = i as f64;
            let oscillation = [(4.*(t+j).cos()) as f32, (6.*(t*1.3+j).sin()) as f32,
                               (6.*(t*0.8+j).cos()) as f32];
            let mut v = [0f32; 3];
            for k in 0..3 {
                let local = home[i][k]+oscillation[k];
                v[k] = ((anchor[k]+local)-pos[i][k])*3.;
            }
            let len = (v[0]*v[0]+v[1]*v[1]+v[2]*v[2]).sqrt();
            if len > speed[i] {
                for value in &mut v { *value = (*value/len)*speed[i]; }
            }
            for k in 0..3 { pos[i][k] += v[k]*DT as f32; }
        }
    }
    let us = start.elapsed().as_secs_f64()*1e6 / STEPS as f64;
    let mut check = [0f64; 3];
    for (i, p) in pos.iter().enumerate() {
        let weight = (i%17+1) as f64 / n as f64;
        for k in 0..3 { check[k] += p[k] as f64*weight; }
    }
    println!("RESULT {n} {us:.9} {:.9} {:.9} {:.9}", check[0], check[1], check[2]);
}

fn main() {
    for n in [24, 120, 500, 2000] {
        for _ in 0..8 { run_batch(n); }
    }
}
