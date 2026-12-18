# Stage 1: compile the C program
FROM gcc:13 AS build
WORKDIR /src
COPY converter.c .
RUN gcc -O2 -Wall -Wextra -static -o converter converter.c

# Stage 2: small runtime image with the web server + compiled binary
FROM python:3.12-slim
WORKDIR /app
COPY --from=build /src/converter /app/converter
COPY server.py index.html /app/
RUN useradd --system appuser
USER appuser
ENV PORT=8000
EXPOSE 8000
CMD ["python3", "server.py"]
