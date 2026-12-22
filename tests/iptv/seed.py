# seed.py <data dir> <server>: a data folder already signed in to the stand-in provider, past the first-start guide
import json, sys
json.dump({"iptv": {"server": sys.argv[2], "user": "demo", "pass": "demo pass+1"}, "authKey": "test", "user": {"_id": "test", "email": "demo", "iptvMax": 1, "iptvFormats": "m3u8,ts"},
           "guideSeen": "1", "guideVer": "1.2", "whatsNewSeen": "1.0.0", "homeCustomized": "1", "supNever": "1"}, open(sys.argv[1] + "/state.json", "w"))
