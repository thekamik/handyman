use handyman::Session;

const BASE_URL: &str = "http://localhost:5000";

fn main() -> anyhow::Result<()> {
    let session = Session::new(BASE_URL)?;

    let page = session.get("/").send()?;
    println!("HTTP {}", page.status());
    println!("{}", page.text()?);

    Ok(())
}
