FROM python:3.12-slim
WORKDIR /app
COPY cyd_bridge.py claude_state.py config.json ./
USER 10001
EXPOSE 8787
CMD ["python", "-u", "cyd_bridge.py"]
