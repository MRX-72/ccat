// Rust sample
use std::collections::HashMap;

#[derive(Debug, Clone)]
struct Point {
    x: f64,
    y: f64,
}

impl Point {
    fn norm(&self) -> f64 {
        (self.x * self.x + self.y * self.y).sqrt()
    }
}

fn main() {
    let mut scores: HashMap<&str, i32> = HashMap::new();
    scores.insert("ada", 10);
    let p = Point { x: 3.0, y: 4.0 };
    let label: &'static str = "point";
    println!("{} {} {:?}", label, p.norm(), scores.get("ada"));
}
