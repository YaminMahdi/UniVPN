FROM ubuntu:22.04 AS builder
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++ pkg-config qtbase5-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY cli/univpn.cpp cli/univpn.json ./
RUN /usr/lib/qt5/bin/moc $(pkg-config --cflags Qt5Widgets) univpn.cpp -o univpn.moc && \
    g++ -O2 -Wall -Wextra -std=c++17 -fPIC -shared univpn.cpp -o libunivpn.so $(pkg-config --cflags --libs Qt5Widgets)

FROM ubuntu:22.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    iproute2 curl openssh-client iputils-ping netcat-openbsd procps kmod net-tools openssl ca-certificates \
    libgl1 libglib2.0-0 libfontconfig1 libdbus-1-3 fonts-dejavu-core && \
    rm -rf /var/lib/apt/lists/* && useradd -m -u 1000 vpnuser
WORKDIR /opt/UniVPN
COPY UniVPN UniVPNUpdate qt.conf ./
COPY lib/ lib/
COPY plugins/ plugins/
COPY image/ image/
COPY fonts/ fonts/
COPY language/ language/
COPY serviceclient/ serviceclient/
COPY promote/ promote/
COPY --from=builder /src/libunivpn.so plugins/generic/
COPY cli/sysconfig.ini.default sysconfig.ini
COPY cli/start ./
RUN mkdir -p certificate config update bak log /opt/apps/cn.com.huawei-security-commercial-alliance.univpn && \
    ln -s /opt/UniVPN /opt/apps/cn.com.huawei-security-commercial-alliance.univpn/files && \
    chmod -R a+rX . && chmod 755 UniVPN promote/UniVPNPromoteService start && \
    chmod 4755 serviceclient/UniVPNCS && touch certinfo.txt && chown vpnuser:vpnuser certinfo.txt config sysconfig.ini
ENTRYPOINT ["/opt/UniVPN/start"]
