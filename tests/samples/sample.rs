use std::collections::HashMap;

/// Documentation
#[derive(Debug, Clone)]
pub struct Point<'a> {
    name: &'a str,
    x: i32,
}

fn main() {
    let mut points: HashMap<String, Point> = HashMap::new();
    points.insert("a".to_string(), Point { name: r#"raw"#, x: 0xFF });
    for (key, point) in &points {
        println!("{key}: {:?} {}", point, 'c'); // print
    }
    /* A comment */
}
