#!/bin/bash
# DENTRO da VM: ponto de acesso Wi-Fi simulado (rede CasaDoTeste, senha segredo123). Precisa de kernel-modules-internal, hostapd e dnsmasq
echo 'polkit.addRule(function(a, s) { return "yes"; });' | sudo tee /etc/polkit-1/rules.d/00-teste.rules >/dev/null # quem a tira e o guest-session.sh
sudo nmcli radio wifi on; systemctl is-active -q ap && ip -br l show wlan1 | grep -q "UP " && exit
mkdir -p ~/ap; printf 'interface=wlan1\nssid=CasaDoTeste\nhw_mode=g\nchannel=1\nwpa=2\nwpa_key_mgmt=WPA-PSK\nrsn_pairwise=CCMP\nwpa_passphrase=segredo123\n' > ~/ap/ap.conf
sudo systemctl stop ap apdhcp 2>/dev/null; sudo modprobe -r mac80211_hwsim; sudo modprobe mac80211_hwsim radios=2 || exit 1
sleep 1; sudo nmcli dev set wlan1 managed no; sudo setenforce 0; sudo ip addr add 10.9.0.1/24 dev wlan1
sudo systemd-run -q --collect --unit=ap hostapd $HOME/ap/ap.conf; sleep 1
sudo systemd-run -q --collect --unit=apdhcp dnsmasq -d -p 0 -i wlan1 --bind-interfaces -F 10.9.0.10,10.9.0.50
