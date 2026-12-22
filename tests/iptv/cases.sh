# the cases of shots.sh: name, seconds at most, signed in, frames to picture, SCRIPT (keys at frames), environment
# (signed in, "Who's watching?" comes first: OK answers it)
shot typed    50 0 "160 450" SCRIPT="100:ok,105:text 127.0.0.1:@PORT,110:ok,115:ok,120:text demo,125:ok,130:ok,135:text demo pass+1,140:ok,170:ok" -u SB_NO_TEXTINPUT
shot wrong    30 0 "300" SCRIPT="100:ok,105:text 127.0.0.1:@PORT,110:ok,115:ok,120:text demo,125:ok,130:ok,135:text nope,140:ok,170:ok" -u SB_NO_TEXTINPUT
shot expired  30 0 "300" SCRIPT="100:ok,105:text 127.0.0.1:@PORT,110:ok,115:ok,120:text demo,125:ok,130:ok,135:text demo pass+1,140:ok,170:ok" -u SB_NO_TEXTINPUT EXPIRED=1
shot phone    50 0 "500" SB_PHONE_TOKEN=0123456789abcdef
shot home     50 1 "330 500" SCRIPT="200:ok,360:down,390:down,420:right"
shot movie    55 1 "400 560" SCRIPT="200:ok,410:ok,540:down" SB_OPEN="detail:movie:iptvm_5003"
shot series   55 1 "400 560" SCRIPT="200:ok,410:ok,540:down" SB_OPEN="detail:series:iptvs_801"
shot live     50 1 "400 560" SCRIPT="200:ok,300:hub,410:ok"
shot settings 40 1 "400" SCRIPT="200:ok" SB_OPEN="settings:Playback"
shot account  40 1 "400" SCRIPT="200:ok" SB_OPEN="settings:Log out"
shot source   40 1 "400" SCRIPT="200:ok" SB_OPEN="settings:Channels and titles"
shot about    40 1 "400" SCRIPT="200:ok" SB_OPEN="settings:About"
shot search   40 1 "450" SCRIPT="200:ok" SB_OPEN="search:golden"
shot big      50 1 "450" SCRIPT="200:ok" SB_OPEN="search:bulk" BIG=120000 SLOW=1500
shot episode  55 1 "520" SCRIPT="200:ok,400:down,430:down,460:ok" SB_OPEN="detail:series:iptvs_801"
# artwork looked up by title (needs the internet), drawn at 3840x2160
shot art4k    58 1 "440" SCRIPT="200:ok,330:down" SB_WINDOW=1920x1080 FAMOUS=1
shot art4kmovie 58 1 "440" SCRIPT="200:ok" SB_WINDOW=1920x1080 FAMOUS=1 SB_OPEN="detail:movie:iptvm_5001"
shot splash   20 1 "45" FAMOUS=1
shot art4kdisc 58 1 "480" SB_WINDOW=1920x1080 FAMOUS=1 SCRIPT="200:ok,300:up,320:left,340:ok,380:down"
