--TEST--
openssl_pkey_new() Curve25519 and Curve448 key data that is not a non-empty string
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_X25519")) die("skip X25519 not available");
if (OPENSSL_VERSION_NUMBER < 0x30000000) die("skip OpenSSL 3.0+ required");
?>
--FILE--
<?php
foreach (["x25519", "ed25519", "x448", "ed448"] as $name) {
    echo $name, "\n";
    $d = openssl_pkey_get_details(openssl_pkey_new([$name => []]))[$name];

    foreach ([null, "", 1] as $value) {
        $key = openssl_pkey_new([$name => ["priv_key" => $value, "pub_key" => $d["pub_key"]]]);
        $details = openssl_pkey_get_details($key)[$name];
        var_dump($details["pub_key"] === $d["pub_key"], isset($details["priv_key"]));
        var_dump(openssl_pkey_new([$name => ["priv_key" => $value]]));
    }

    $key = openssl_pkey_new([$name => ["priv_key" => $d["priv_key"], "pub_key" => null]]);
    var_dump(openssl_pkey_get_details($key)[$name]["priv_key"] === $d["priv_key"]);
    var_dump(openssl_pkey_new([$name => ["seed" => str_repeat("a", 32)]]));
}
?>
--EXPECT--
x25519
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
ed25519
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
x448
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
ed448
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
bool(false)
bool(true)
bool(false)
