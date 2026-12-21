FROM debian:trixie-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ cmake make pkg-config libpqxx-dev libsodium-dev nlohmann-json3-dev
WORKDIR /app
COPY CMakeLists.txt .
COPY src src
COPY vendor vendor
COPY tests tests
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && ctest --test-dir build --output-on-failure

FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends libpqxx-7.10 libsodium23 && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY --from=build /app/build/contacthub .
COPY web web
USER 10001
CMD ["./contacthub"]
