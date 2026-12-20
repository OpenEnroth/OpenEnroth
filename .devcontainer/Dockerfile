# Resolute is 26.04. A plain ubuntu:26.04 builds on whatever copy Docker has cached, and older ones take arm64 packages
# from ports.ubuntu.com, which has no amd64 packages for the x86-64 glibc step below.
FROM ubuntu:resolute-20261123

ARG TZ
ENV TZ="$TZ"

ARG CMAKE_VERSION=4.3.0
ARG NODE_VERSION=24
ARG GIT_DELTA_VERSION=0.18.2
ARG ZSH_IN_DOCKER_VERSION=1.2.0
# Also pinned in .github/workflows/lint.yml and HACKING.md.
ARG DOXYGEN_VERSION=1.18.0
# Also pinned in .github/workflows/lint.yml and HACKING.md.
ARG LLS_VERSION=3.19.2
# Also pinned in .github/workflows/lint.yml and HACKING.md.
ARG CLANG_TIDY_VERSION=23.1.6
# Also pinned in .github/workflows/lint.yml and HACKING.md.
ARG ACTIONLINT_VERSION=1.7.12
# Also pinned in .github/workflows/build_all.yml, HACKING.md and the Dependencies repo.
ARG JAVA_VERSION=17
# Also pinned in android/openenroth/build.gradle, .github/workflows/build_all.yml, HACKING.md and the Dependencies repo.
ARG NDK_VERSION=28.1.13356709
# Matches compileSdkVersion in android/openenroth/build.gradle.
ARG ANDROID_PLATFORM=31
# Matches the default of AGP 7.3.1, which android/build.gradle pins.
ARG ANDROID_BUILD_TOOLS_VERSION=30.0.3
ARG ANDROID_PLATFORM_TOOLS_VERSION=37.0.1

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
  shellcheck \
  linux-perf \
  valgrind

# Install fresh CMake (ztd_text requires >= 3.31).
RUN wget -qO /tmp/cmake.sh "https://github.com/Kitware/CMake/releases/download/v${CMAKE_VERSION}/cmake-${CMAKE_VERSION}-linux-$(uname -m).sh" && \
  sh /tmp/cmake.sh --skip-license --prefix=/usr/local && \
  rm /tmp/cmake.sh

RUN curl -fsSLo /tmp/nodesource_setup.sh "https://deb.nodesource.com/setup_${NODE_VERSION}.x" && \
  bash /tmp/nodesource_setup.sh && \
  rm /tmp/nodesource_setup.sh && \
  apt-get install -y --no-install-recommends nodejs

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

RUN ARCH=$(dpkg --print-architecture) && \
  wget "https://github.com/dandavison/delta/releases/download/${GIT_DELTA_VERSION}/git-delta_${GIT_DELTA_VERSION}_${ARCH}.deb" && \
  dpkg -i "git-delta_${GIT_DELTA_VERSION}_${ARCH}.deb" && \
  rm "git-delta_${GIT_DELTA_VERSION}_${ARCH}.deb"

# Build doxygen from source for the documentation check, because its only Linux release binary is x86-64.
RUN DOXYGEN_TAG=$(echo "$DOXYGEN_VERSION" | tr . _) && \
  wget -qO /tmp/doxygen.tar.gz "https://github.com/doxygen/doxygen/releases/download/Release_${DOXYGEN_TAG}/doxygen-${DOXYGEN_VERSION}.src.tar.gz" && \
  tar xzf /tmp/doxygen.tar.gz -C /tmp && \
  cmake -S "/tmp/doxygen-${DOXYGEN_VERSION}" -B /tmp/doxygen-build -G Ninja -DCMAKE_BUILD_TYPE=Release && \
  cmake --build /tmp/doxygen-build && \
  cmake --install /tmp/doxygen-build && \
  rm -rf /tmp/doxygen.tar.gz "/tmp/doxygen-${DOXYGEN_VERSION}" /tmp/doxygen-build

# Install lua-language-server, which the check_style target picks up from PATH. Unpacked outside /workspace on purpose,
# inside it the server lints its own lua sources.
#
# $USERNAME owns the install because the server writes its definitions of the Lua builtins into a subfolder when it
# starts. Without them string, integer and the other builtin types are all undefined.
RUN ARCH=$(dpkg --print-architecture) && \
  case "$ARCH" in \
    amd64) LLS_ARCH=x64 ;; \
    arm64) LLS_ARCH=arm64 ;; \
    *) echo "No lua-language-server build for $ARCH" >&2 && exit 1 ;; \
  esac && \
  mkdir -p /opt/lua-language-server && \
  wget -qO /tmp/lls.tar.gz "https://github.com/LuaLS/lua-language-server/releases/download/${LLS_VERSION}/lua-language-server-${LLS_VERSION}-linux-${LLS_ARCH}.tar.gz" && \
  tar xzf /tmp/lls.tar.gz -C /opt/lua-language-server && \
  chown -R $USERNAME:$USERNAME /opt/lua-language-server && \
  rm /tmp/lls.tar.gz && \
  ln -s /opt/lua-language-server/bin/lua-language-server /usr/local/bin/lua-language-server

# Install clang-tidy and run-clang-tidy for the check_tidy target.
RUN pip install --break-system-packages "clang-tidy==${CLANG_TIDY_VERSION}"

# Install actionlint for the workflow check.
RUN ARCH=$(dpkg --print-architecture) && \
  wget -qO /tmp/actionlint.tar.gz "https://github.com/rhysd/actionlint/releases/download/v${ACTIONLINT_VERSION}/actionlint_${ACTIONLINT_VERSION}_linux_${ARCH}.tar.gz" && \
  tar xzf /tmp/actionlint.tar.gz --no-same-owner -C /usr/local/bin actionlint && \
  rm /tmp/actionlint.tar.gz

# Install the JDK and sdkmanager for the Android build.
RUN apt-get update && apt-get install -y --no-install-recommends "openjdk-${JAVA_VERSION}-jdk-headless" sdkmanager

# Install a 32-bit C compiler for luajit's buildvm, which the Android build needs for the armeabi-v7a and x86 targets.
# On amd64 that's gcc -m32. gcc on arm64 has no -m32, so thirdparty/CMakeLists.txt uses the i686 cross compiler there.
RUN ARCH=$(dpkg --print-architecture) && \
  case "$ARCH" in \
    amd64) PACKAGES="gcc-multilib" ;; \
    arm64) PACKAGES="gcc-i686-linux-gnu libc6-dev-i386-cross" ;; \
    *) echo "No 32-bit C compiler for $ARCH" >&2 && exit 1 ;; \
  esac && \
  apt-get update && apt-get install -y --no-install-recommends $PACKAGES

# On arm64, install the x86-64 glibc and zlib. Google ships the NDK, the SDK build tools and aapt2 for x86-64 only, so
# they run under the host's x86-64 emulation (Rosetta on Docker Desktop) and need these.
RUN if [ "$(dpkg --print-architecture)" = arm64 ]; then \
    dpkg --add-architecture amd64 && \
    apt-get update && apt-get install -y --no-install-recommends libc6:amd64 zlib1g:amd64; \
  fi

# Install the Android SDK and the NDK. AGP downloads anything else it needs at build time, so $USERNAME owns the SDK.
ENV ANDROID_HOME=/opt/android-sdk
RUN yes | sdkmanager --licenses && \
  sdkmanager "platforms;android-${ANDROID_PLATFORM}" "platform-tools;${ANDROID_PLATFORM_TOOLS_VERSION}" "build-tools;${ANDROID_BUILD_TOOLS_VERSION}" "ndk;${NDK_VERSION}" && \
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
RUN wget -qO /tmp/zsh-in-docker.sh "https://github.com/deluan/zsh-in-docker/releases/download/v${ZSH_IN_DOCKER_VERSION}/zsh-in-docker.sh" && \
  sh /tmp/zsh-in-docker.sh \
  -p git \
  -p fzf \
  -a "export PROMPT_COMMAND='history -a' && export HISTFILE=/commandhistory/.bash_history" \
  -x && \
  rm /tmp/zsh-in-docker.sh

# Install Claude
RUN npm install -g @anthropic-ai/claude-code@latest

# Copy and set up firewall script
COPY init-firewall.sh /usr/local/bin/
USER root
RUN chmod +x /usr/local/bin/init-firewall.sh && \
  echo "$USERNAME ALL=(root) NOPASSWD: /usr/local/bin/init-firewall.sh" > /etc/sudoers.d/$USERNAME-firewall && \
  chmod 0440 /etc/sudoers.d/$USERNAME-firewall
USER $USERNAME
