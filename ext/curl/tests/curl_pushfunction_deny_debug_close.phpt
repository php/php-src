--TEST--
CURLMOPT_PUSHFUNCTION deny detaches debug handler before libcurl closes easy handle
--EXTENSIONS--
curl
--SKIPIF--
<?php
include 'skipif-nocaddy.inc';

$curl_version = curl_version();
if ($curl_version['version_number'] < 0x080100) {
    exit("skip: test may crash with curl < 8.1.0");
}
if (getenv('SKIP_ASAN') && $curl_version['version_number'] < 0x080700) {
    die('xleak libcurl before 8.7.0 leaks when a push is denied');
}
?>
--FILE--
<?php
$pushed = 0;
$callback = function ($parent_ch, $pushed_ch, array $headers) use (&$pushed) {
    $pushed++;
    return CURL_PUSH_DENY;
};

$mh = curl_multi_init();
curl_multi_setopt($mh, CURLMOPT_PIPELINING, CURLPIPE_MULTIPLEX);
curl_multi_setopt($mh, CURLMOPT_PUSHFUNCTION, $callback);

$ch = curl_init();
curl_setopt($ch, CURLOPT_URL, "https://localhost/serverpush");
curl_setopt($ch, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_2_0);
curl_setopt($ch, CURLOPT_RETURNTRANSFER, 1);
curl_setopt($ch, CURLINFO_HEADER_OUT, true);
curl_setopt($ch, CURLOPT_COOKIEJAR, __DIR__ . '/nonexistent_dir/cookies.txt');
curl_setopt($ch, CURLOPT_COOKIELIST, "localhost\tFALSE\t/\tFALSE\t0\tfoo\tbar");
curl_multi_add_handle($mh, $ch);

do {
    curl_multi_exec($mh, $active);
    $info = curl_multi_info_read($mh);
} while ($info === false || $info['msg'] !== CURLMSG_DONE);

var_dump(curl_multi_getcontent($ch));
var_dump($pushed);
?>
--EXPECT--
string(13) "main response"
int(1)
