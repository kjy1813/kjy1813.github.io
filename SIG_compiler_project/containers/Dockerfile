FROM ubuntu@sha256:0441d7a15b4d567b3e581c598cea45bd2f38cb2834c3b706550c8bebf075064f

RUN apt-get update \
    && apt-get install --no-install-recommends -y \
        build-essential=12.10ubuntu1 \
        ca-certificates=20261130ubuntu0.24.04.1 \
        cmake=3.28.3-1build7 \
        curl=8.5.0-2ubuntu10.16 \
        gdb=15.1-1ubuntu1~24.04.1 \
        git=1:2.43.0-1ubuntu7.5 \
        ninja-build=1.11.1-2 \
        pkg-config=1.8.1-2build1 \
        python3=3.12.3-0ubuntu2.1 \
        python3-dev=3.12.3-0ubuntu2.1 \
        python3-venv=3.12.3-0ubuntu2.1 \
    && rm -rf /var/lib/apt/lists/*

RUN ln -s /usr/local/cuda-13.2 /usr/local/cuda

ENV CUDA_HOME=/usr/local/cuda-13.2
ENV PATH=/usr/local/cuda-13.2/bin:${PATH}
ENV LD_LIBRARY_PATH=/usr/local/cuda-13.2/targets/sbsa-linux/lib:/usr/local/nvidia/lib:/usr/local/nvidia/lib64

WORKDIR /workspace
CMD ["sleep", "infinity"]
