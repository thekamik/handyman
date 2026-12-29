//! HTTP session: reqwest's client combined with a base URL.

use std::time::Duration;

use reqwest::blocking::{Client, ClientBuilder, RequestBuilder};
use reqwest::{Method, redirect};

/// Keeps cookies (in memory) and open connections between requests to one server.
///
/// Every method returns a reqwest `RequestBuilder`: add headers, a form or JSON, then call `send()`.
/// `send()` fails only when there is no response; statuses such as 403 or 404 are normal responses.
///
/// ```no_run
/// use handyman::Session;
///
/// # fn main() -> anyhow::Result<()> {
/// let session = Session::new("http://localhost:5000")?;
/// let page = session.get("/").send()?.text()?;
/// let answer = session.post("/flags").form(&[("flag", "handyman{...}")]).send()?;
/// # Ok(())
/// # }
/// ```
pub struct Session {
    client: Client,
    base_url: String,
}

impl Session {
    /// A session with the settings of [`Session::client_builder`].
    pub fn new(base_url: &str) -> reqwest::Result<Self> {
        Self::with_client(base_url, Self::client_builder())
    }

    /// A session with custom settings, e.g. another redirect policy or default headers.
    pub fn with_client(base_url: &str, builder: ClientBuilder) -> reqwest::Result<Self> {
        Ok(Self {
            client: builder.build()?,
            // Paths start with "/", so drop it from the end of the base URL
            base_url: base_url.trim_end_matches('/').to_owned(),
        })
    }

    /// Default settings: cookies on, a 10 second time limit, and redirects returned as normal
    /// 3xx responses, so that every step can be inspected.
    pub fn client_builder() -> ClientBuilder {
        Client::builder()
            .cookie_store(true)
            .redirect(redirect::Policy::none())
            .timeout(Duration::from_secs(10))
    }

    pub fn get(&self, path: &str) -> RequestBuilder {
        self.request(Method::GET, path)
    }

    pub fn post(&self, path: &str) -> RequestBuilder {
        self.request(Method::POST, path)
    }

    /// Any other method. `path` is relative to the base URL, or a full http:// URL.
    pub fn request(&self, method: Method, path: &str) -> RequestBuilder {
        self.client.request(method, self.url(path))
    }

    fn url(&self, path: &str) -> String {
        if path.starts_with("http://") || path.starts_with("https://") {
            path.to_owned()
        } else {
            format!("{}/{}", self.base_url, path.trim_start_matches('/'))
        }
    }
}
