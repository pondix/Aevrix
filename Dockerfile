FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends build-essential clang openssh-client libcurl4 libsqlite3-0 ca-certificates && rm -rf /var/lib/apt/lists/*
WORKDIR /opt/aevrix
COPY native/ native/
COPY runtime/ runtime/
COPY install.sh .
RUN sh install.sh && install -m 0755 bin/aevc /usr/local/bin/aevc
WORKDIR /work
# Set --user on docker run (or Compose AEVRIX_UID/AEVRIX_GID) to preserve ownership.
USER 1000:1000
ENTRYPOINT ["aevc"]
CMD ["--help"]
