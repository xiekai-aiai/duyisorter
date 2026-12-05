whoami                                      # 必须为 root
loginctl show-session "$XDG_SESSION_ID" | grep -E 'Name|Service|Desktop|Type|Active'
grep -v '^#' /etc/lightdm/lightdm.conf | grep -v '^$'   # 确认 autologin-user=root 仍在
echo "DISPLAY=$DISPLAY XAUTHORITY=$XAUTHORITY"
ls -ld /opt/app /opt/app/userdata
stat -c '%U:%G %n' /opt/app/mystart.sh /opt/app/DuySorter /opt/app/userdata/duy.log 2>/dev/null
ls -l /etc/xdg/autostart/duysorter.desktop 2>/dev/null || echo 'autostart 项不存在'
pgrep -a -f 'DuySorter|mystart.sh|xfwm4|eGTouchD'
systemctl is-active x11vnc