/* IPTV: an Xtream Codes account (server address, username, password) as the app's only source.
   The rest of the app speaks the addon protocol (catalogs, title pages, streams as JSON). This module answers that
   protocol inside the app: an address starting with "iptv://" never reaches the network, core/net.c hands it here on a
   worker thread and it is answered from the provider's player_api.php.
     iptv://signin (POST {"server","user","pass"})         a sign-in tried: {"result":{"authKey","user"}} or {"error":{"message"}}
     iptv://<account>/addons.json                          the account's one source, with its catalogs
     iptv://<account>/catalog/<type>/<id>[/<extra>].json   a list (genre, search, skip)
     iptv://<account>/suggest/any/<words>.json             a few titles of every kind
     iptv://<account>/meta/<type>/<id>.json                a title's page
     iptv://<account>/stream/<type>/<id>.json              what plays
   Ids: iptvl_<n> a channel, iptvm_<n> a film, iptvs_<n> a series, iptvs_<n>:<season>:<episode> an episode. */
#ifndef SB_IPTV_H
#define SB_IPTV_H
#include <stddef.h>

#define IPTV_SCHEME "iptv://"

typedef struct { char server[256], user[128], pass[128]; } IptvLogin;

/* what a person typed, made into an account: a missing "http://" added, a trailing path taken off; a whole playlist link
   (".../get.php?username=a&password=b") pasted as the server fills the three fields. 0: no server in it */
int  iptv_login_parse(const char *server, const char *user, const char *pass, IptvLogin *out);

/* the account in use (any thread may ask; set from the main thread). formats: the provider's allowed_output_formats,
   comma separated ("m3u8,ts"), "" when not told; maxConn 0: not told */
void iptv_account_set(const IptvLogin *l, const char *formats, int maxConn);
void iptv_account_clear(void);
int  iptv_max_connections(void);
void iptv_key(const IptvLogin *l, char *out, size_t cap);   /* a short name for the account, with nothing of it readable */
int  iptv_is_id(const char *id);                            /* one of this module's ids */
int  iptv_is_stream(const char *url);                       /* an address on the account's own server */
/* only one stream may be open at a time (the account's max_connections is 1, or not told) */
int  iptv_one_connection(void);

/* the answer to an iptv:// address (worker threads: it may block on the provider). malloc'd JSON, NUL-terminated */
char *iptv_answer(const char *url, const char *post, size_t *len, int *status);

#endif
