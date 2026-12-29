"""Exercise 0: debug endpoints for testing HTTP clients. It has no flag and does not count towards progress."""

import json
import time

from flask import Blueprint, Response, abort, redirect, render_template, request, url_for

NUMBER = 0
TITLE = "Debug serwera"
CATEGORY = "narzędzia"

MAX_REDIRECTS = 20
MAX_DELAY_MS = 5000
MAX_BYTES = 1024 * 1024

bp = Blueprint(f"exercise{NUMBER}", __name__, url_prefix=f"/exercise{NUMBER}", template_folder="templates")


@bp.get("/")
def index():
    return render_template(f"exercise{NUMBER}.html", number=NUMBER, title=TITLE, category=CATEGORY)


@bp.route("/echo", methods=["GET", "POST", "PUT", "PATCH", "DELETE"])
def echo():
    """Describe the received request as JSON."""
    # Read the raw body first: parsing the form would consume it
    body = request.get_data()
    data = {
        "method": request.method,
        "path": request.path,
        "query": request.args.to_dict(),
        "headers": dict(request.headers),
        "cookies": request.cookies.to_dict(),
        "form": request.form.to_dict(),
        "json": request.get_json(silent=True),
        "body": body.decode("utf-8", errors="replace"),
        "body_size": len(body),
    }
    # Not jsonify: its spacing depends on debug mode, and clients may search this text directly
    return Response(json.dumps(data, indent=2, ensure_ascii=False), mimetype="application/json")


@bp.get("/status/<int:code>")
def status(code: int):
    if not 200 <= code <= 599:
        abort(400)
    return Response(f"status {code}\n", status=code, mimetype="text/plain")


@bp.get("/headers")
def headers():
    """A response with a custom header and a header that appears twice."""
    response = Response("headers\n", mimetype="text/plain")
    response.headers["X-Debug"] = "hello"
    response.headers.add("X-Repeated", "first")
    response.headers.add("X-Repeated", "second")
    return response


@bp.get("/cookies/set")
def set_cookies():
    """Set one cookie for every query parameter, e.g. /cookies/set?color=red."""
    response = Response("cookies set\n", mimetype="text/plain")
    for name, value in request.args.items():
        response.set_cookie(name, value, path=f"/exercise{NUMBER}")
    return response


@bp.get("/redirect/<int:count>")
def redirects(count: int):
    """Redirect `count` times, then end at /echo."""
    if count > MAX_REDIRECTS:
        abort(400)
    if count <= 1:
        return redirect(url_for(".echo"))
    return redirect(url_for(".redirects", count=count - 1))


@bp.get("/delay/<int:ms>")
def delay(ms: int):
    if ms > MAX_DELAY_MS:
        abort(400)
    time.sleep(ms / 1000)
    return Response(f"waited {ms} ms\n", mimetype="text/plain")


@bp.get("/bytes/<int:count>")
def binary(count: int):
    """Binary data: bytes 0, 1, ..., 255 repeated up to `count` bytes."""
    if count > MAX_BYTES:
        abort(400)
    return Response((bytes(range(256)) * (count // 256 + 1))[:count], mimetype="application/octet-stream")
