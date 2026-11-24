# Bridge

Reads Prometheus and serves `GET /v1/feed/<package>` on port 8787. It is its own compose project, separate
from any other stack on the host; it only joins the Docker network Prometheus is on.

    cp .env.example .env      # set PROM_NETWORK (docker network ls)
    docker compose up -d --build
    curl -s localhost:8787/v1/feed/rack

Devices use `http://cydbridge.pi-io.net:8787` (wildcard DNS to tank, plain HTTP, no Traefik).

The feed has no login, so keep port 8787 on the LAN. Alert thresholds are in `config.json`.
