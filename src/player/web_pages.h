#ifndef WEB_PAGES_H
#define WEB_PAGES_H

const char* HTML_INDEX = R"=====(
<!DOCTYPE html><html><head><meta name="viewport" content="width=device-width, initial-scale=1">
<style>
    body { background:#121212; color:#eee; font-family:sans-serif; text-align:center; padding:50px 20px; }
    .box { border:2px solid #333; padding:30px; border-radius:15px; background:#1e1e1e; max-width:400px; margin:auto; }
    h2 { color:#FC00; letter-spacing:2px; }
    input { width:90%; padding:12px; margin:20px 0; background:#2c2c2c; color:white; border:1px solid #444; border-radius:5px; }
    button { background:#FC00; color:black; padding:12px; border:none; border-radius:25px; width:100%; font-weight:bold; cursor:pointer; }
</style>
</head><body><div class="box"><h2>SONY WALKMAN</h2><p>Paste YouTube Link</p>
<form action="/dl"><input type="text" name="url" placeholder="https://..." required><button>DOWNLOAD TO WALKMAN</button></form>
</div></body></html>)=====";

#endif