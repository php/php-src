--TEST--
GH-26300 (CURLOPT_SHARE failing during an active transfer leaks the previous CurlShareHandle)
--CREDITS--
Yun Dou
--EXTENSIONS--
curl
--SKIPIF--
<?php
if (curl_version()['version_number'] < 0x081600) die('skip: test works only with curl >= 8.22.0');
?>
--FILE--
<?php
$sh1 = curl_share_init();
$wr = WeakReference::create($sh1);
$sh2 = curl_share_init();

$ch = curl_init('file:///' . ltrim(str_replace('\\', '/', __FILE__), '/'));
curl_setopt($ch, CURLOPT_SHARE, $sh1);
unset($sh1);

$tried = false;
curl_setopt($ch, CURLOPT_WRITEFUNCTION, static function (CurlHandle $ch, string $data) use ($sh2, $wr, &$tried): int {
    if (!$tried) {
        $tried = true;
        var_dump(curl_setopt($ch, CURLOPT_SHARE, $sh2));
        var_dump(curl_errno($ch) === CURLE_BAD_FUNCTION_ARGUMENT);
        var_dump($wr->get() !== null);
    }
    return strlen($data);
});
curl_exec($ch);

var_dump(curl_setopt($ch, CURLOPT_SHARE, $sh2));
var_dump(curl_errno($ch));
var_dump($wr->get() === null);
?>
--EXPECT--
bool(false)
bool(true)
bool(true)
bool(true)
int(0)
bool(true)
