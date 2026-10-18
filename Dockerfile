# Use the local ubuntu:20.04 as the base image
FROM ubuntu

# # Set environment variables
# ENV DEBIAN_FRONTEND=noninteractive

# Update package lists and install some basic software
RUN apt-get update && \
    apt-get install -y \
    build-essential cmake  \
    pkg-config \
    autoconf automake libtool

# Create a working directory
WORKDIR /app

# Copy files from the current directory to the /app directory in the container
COPY ./docker_src /app/

RUN cd /app/bin && ./run.sh build_full && rm -rf /app/src

# Expose port
EXPOSE 8080

# # Set the command to run when the container starts
CMD ["cd /app/bin && ./run.sh r"]