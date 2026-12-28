# A comment
FROM ubuntu:24.04 AS build
ARG VERSION=1.0
ENV NAME="Tystie"
RUN apt-get update && \
    apt-get install -y curl
COPY --from=build /app /app
EXPOSE 8080
ENTRYPOINT ["/app/run", "--port", "8080"]
