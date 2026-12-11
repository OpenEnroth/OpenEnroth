FROM ubuntu:26.04

ARG TZ
ENV TZ="$TZ"

ARG CLAUDE_CODE_VERSION=latest

# Install basic development tools, iptables/ipset, and C++ build toolchain.
#
# Inside the container perf also needs PERFMON from devcontainer.json, and a perf_event_paranoid of at most 2 on the
# host. Docker Desktop on macOS has 2, Ubuntu and Debian hosts default to 4 and 3.
RUN apt-get update && apt-get install -y --no-install-recommends \
  less \
  git \
  git-lfs \
  procps \
  sudo \
  fzf \
  zsh \
  man-db \
  unzip \
  p7zip-full \
  unar \
  libarchive-tools \
  innoextract \
  gnupg2 \
  gh \
  iptables \
  ipset \
  iproute2 \
  dnsutils \
  dnsmasq-base \
  jq \
  nano \
  vim \
  imagemagick \
  python3-pip \
  python3-pil \
  python3-numpy \
  python3-capstone \
  python3-pefile \
  binutils-multiarch \
  wget \
  ca-certificates \
  curl \
  gcc \
  g++ \
  ninja-build \
  # luajit-cmake configures its host tools with CMake's default generator, which needs make.
  make \
  flex \
  bison \
  pkg-config \
  mold \
  libgl-dev \
  libx11-dev \
  libxext-dev \
  libxrandr-dev \
  libxcursor-dev \
  libxi-dev \
  libxfixes-dev \
  libwayland-dev \
  libxkbcommon-dev \
  libasound2-dev \
  libpulse-dev \
  libpipewire-0.3-dev \
  xvfb \
  mesa-utils \
  ccache \
  linux-perf \
  valgrind \
  && apt-get clean && rm -rf /var/lib/apt/lists/*

# Install fresh CMake (ztd_text requires >= 3.31).
RUN wget -qO /tmp/cmake.sh "https://github.com/Kitware/CMake/releases/download/v4.3.0/cmake-4.3.0-linux-$(uname -m).sh" && \
  sh /tmp/cmake.sh --skip-license --prefix=/usr/local && \
  rm /tmp/cmake.sh

# Install Node.js 22.
RUN curl -fsSL https://deb.nodesource.com/setup_22.x | bash - && \
  apt-get install -y --no-install-recommends nodejs && \
  apt-get clean && rm -rf /var/lib/apt/lists/*

ARG USERNAME=ubuntu

# Ensure default user has access to /usr/local/share
RUN mkdir -p /usr/local/share/npm-global && \
  chown -R $USERNAME:$USERNAME /usr/local/share

# Persist bash history.
RUN mkdir /commandhistory \
  && touch /commandhistory/.bash_history \
  && chown -R $USERNAME /commandhistory

# Set `DEVCONTAINER` environment variable to help with orientation
ENV DEVCONTAINER=true

# Create workspace and config directories and set permissions
RUN mkdir -p /workspace /home/$USERNAME/.claude && \
  chown -R $USERNAME:$USERNAME /workspace /home/$USERNAME/.claude

WORKDIR /workspace

ARG GIT_DELTA_VERSION=0.18.2
RUN ARCH=$(dpkg --print-architecture) && \
  wget "https://github.com/dandavison/delta/releases/download/${GIT_DELTA_VERSION}/git-delta_${GIT_DELTA_VERSION}_${ARCH}.deb" && \
  dpkg -i "git-delta_${GIT_DELTA_VERSION}_${ARCH}.deb" && \
  rm "git-delta_${GIT_DELTA_VERSION}_${ARCH}.deb"

# Build doxygen from source for the documentation check, because its only Linux release binary is x86-64. The version
# is also pinned in .github/workflows/lint.yml and HACKING.md.
ARG DOXYGEN_VERSION=1.18.0
RUN DOXYGEN_TAG=$(echo "$DOXYGEN_VERSION" | tr . _) && \
  wget -qO /tmp/doxygen.tar.gz "https://github.com/doxygen/doxygen/releases/download/Release_${DOXYGEN_TAG}/doxygen-${DOXYGEN_VERSION}.src.tar.gz" && \
  tar xzf /tmp/doxygen.tar.gz -C /tmp && \
  cmake -S "/tmp/doxygen-${DOXYGEN_VERSION}" -B /tmp/doxygen-build -G Ninja -DCMAKE_BUILD_TYPE=Release && \
  cmake --build /tmp/doxygen-build && \
  cmake --install /tmp/doxygen-build && \
  rm -rf /tmp/doxygen.tar.gz "/tmp/doxygen-${DOXYGEN_VERSION}" /tmp/doxygen-build

# Install lua-language-server, which the check_style target picks up from PATH. Without it the lua half of the target
# silently checks nothing, so style breakages that CI rejects don't reproduce locally. Unpacked outside /workspace on
# purpose, inside it the server lints its own lua sources. The version is also pinned in .github/workflows/lint.yml and
# HACKING.md.
ARG LLS_VERSION=3.19.2
RUN ARCH=$(dpkg --print-architecture) && \
  case "$ARCH" in \
    amd64) LLS_ARCH=x64 ;; \
    arm64) LLS_ARCH=arm64 ;; \
    *) echo "No lua-language-server build for $ARCH" >&2 && exit 1 ;; \
  esac && \
  mkdir -p /opt/lua-language-server && \
  wget -qO /tmp/lls.tar.gz "https://github.com/LuaLS/lua-language-server/releases/download/${LLS_VERSION}/lua-language-server-${LLS_VERSION}-linux-${LLS_ARCH}.tar.gz" && \
  tar xzf /tmp/lls.tar.gz -C /opt/lua-language-server && \
  rm /tmp/lls.tar.gz && \
  ln -s /opt/lua-language-server/bin/lua-language-server /usr/local/bin/lua-language-server

# Install clang-tidy and run-clang-tidy for the check_tidy target. The version is also pinned in
# .github/workflows/lint.yml and HACKING.md.
ARG CLANG_TIDY_VERSION=23.1.6
RUN pip install --no-cache-dir --break-system-packages "clang-tidy==${CLANG_TIDY_VERSION}"

# Install the JDK for the Android build. The version is also pinned in .github/workflows/build_all.yml, HACKING.md and
# the Dependencies repo.
ARG JAVA_VERSION=17
RUN apt-get update && apt-get install -y --no-install-recommends "openjdk-${JAVA_VERSION}-jdk-headless" && \
  apt-get clean && rm -rf /var/lib/apt/lists/*

# Install a 32-bit C compiler for luajit's buildvm, which the Android build needs for the armeabi-v7a and x86 targets.
# On amd64 that's gcc -m32. gcc on arm64 has no -m32, so thirdparty/CMakeLists.txt uses the i686 cross compiler there.
RUN ARCH=$(dpkg --print-architecture) && \
  case "$ARCH" in \
    amd64) PACKAGES="gcc-multilib" ;; \
    arm64) PACKAGES="gcc-i686-linux-gnu libc6-dev-i386-cross" ;; \
    *) echo "No 32-bit C compiler for $ARCH" >&2 && exit 1 ;; \
  esac && \
  apt-get update && apt-get install -y --no-install-recommends $PACKAGES && \
  apt-get clean && rm -rf /var/lib/apt/lists/*

# On arm64, install the x86-64 glibc and zlib. Google ships the NDK, the SDK build tools and aapt2 for x86-64 only, so
# they run under the host's x86-64 emulation (Rosetta on Docker Desktop) and need these. Earlier pulls of ubuntu:26.04
# point apt at ubuntu-ports, which has no amd64 packages.
RUN if [ "$(dpkg --print-architecture)" = arm64 ]; then \
    sed -i 's|http://ports.ubuntu.com/ubuntu-ports/|http://archive.ubuntu.com/ubuntu/|' /etc/apt/sources.list.d/ubuntu.sources && \
    dpkg --add-architecture amd64 && \
    apt-get update && apt-get install -y --no-install-recommends libc6:amd64 zlib1g:amd64 && \
    apt-get clean && rm -rf /var/lib/apt/lists/*; \
  fi

# Install the Android SDK and the NDK. The platform matches compileSdkVersion in android/openenroth/build.gradle, and
# the build tools and platform tools are the ones AGP asks for. AGP downloads anything else at build time, so $USERNAME
# owns the SDK.
ENV ANDROID_HOME=/opt/android-sdk
# Build 15859902 is command-line tools 22.0, the last release whose sdkmanager runs on the JDK alone. Later ones start
# an x86-64 binary, which an arm64 image build would have to emulate.
ARG ANDROID_CMDLINE_TOOLS_BUILD=15859902
# The NDK version is also pinned in android/openenroth/build.gradle, .github/workflows/build_all.yml, HACKING.md and
# the Dependencies repo.
ARG NDK_VERSION=28.1.13356709
RUN wget -qO /tmp/cmdline-tools.zip "https://dl.google.com/android/repository/commandlinetools-linux-${ANDROID_CMDLINE_TOOLS_BUILD}_latest.zip" && \
  mkdir -p "$ANDROID_HOME/cmdline-tools" && \
  unzip -q /tmp/cmdline-tools.zip -d "$ANDROID_HOME/cmdline-tools" && \
  mv "$ANDROID_HOME/cmdline-tools/cmdline-tools" "$ANDROID_HOME/cmdline-tools/latest" && \
  rm /tmp/cmdline-tools.zip && \
  yes | "$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" --licenses > /dev/null && \
  "$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" "platforms;android-31" "platform-tools" "build-tools;30.0.3" "ndk;$NDK_VERSION" && \
  chown -R $USERNAME:$USERNAME "$ANDROID_HOME"

# Set up non-root user
USER $USERNAME

# Install global packages
ENV NPM_CONFIG_PREFIX=/usr/local/share/npm-global
ENV PATH=$PATH:/usr/local/share/npm-global/bin

# Set the default shell to zsh rather than sh
ENV SHELL=/bin/zsh

# Set the default editor and visual
ENV EDITOR=nano
ENV VISUAL=nano

# Default powerline10k theme
ARG ZSH_IN_DOCKER_VERSION=1.2.0
RUN sh -c "$(wget -O- https://github.com/deluan/zsh-in-docker/releases/download/v${ZSH_IN_DOCKER_VERSION}/zsh-in-docker.sh)" -- \
  -p git \
  -p fzf \
  -a "source /usr/share/doc/fzf/examples/key-bindings.zsh" \
  -a "source /usr/share/doc/fzf/examples/completion.zsh" \
  -a "export PROMPT_COMMAND='history -a' && export HISTFILE=/commandhistory/.bash_history" \
  -x

# Install Claude
RUN npm install -g @anthropic-ai/claude-code@${CLAUDE_CODE_VERSION}

# Copy and set up firewall script
COPY init-firewall.sh /usr/local/bin/
USER root
RUN chmod +x /usr/local/bin/init-firewall.sh && \
  echo "$USERNAME ALL=(root) NOPASSWD: /usr/local/bin/init-firewall.sh" > /etc/sudoers.d/$USERNAME-firewall && \
  chmod 0440 /etc/sudoers.d/$USERNAME-firewall
USER $USERNAME
