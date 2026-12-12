--TEST--
openssl_pkey_new() SLH-DSA key creation from raw key data
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S")) die("skip SLH-DSA not available");
?>
--FILE--
<?php
$algs = [
    "slh_dsa_sha2_128s" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S,
    "slh_dsa_sha2_128f" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_128F,
    "slh_dsa_sha2_192s" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_192S,
    "slh_dsa_sha2_192f" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_192F,
    "slh_dsa_sha2_256s" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_256S,
    "slh_dsa_sha2_256f" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_256F,
    "slh_dsa_shake_128s" => OPENSSL_KEYTYPE_SLH_DSA_SHAKE_128S,
    "slh_dsa_shake_128f" => OPENSSL_KEYTYPE_SLH_DSA_SHAKE_128F,
    "slh_dsa_shake_192s" => OPENSSL_KEYTYPE_SLH_DSA_SHAKE_192S,
    "slh_dsa_shake_192f" => OPENSSL_KEYTYPE_SLH_DSA_SHAKE_192F,
    "slh_dsa_shake_256s" => OPENSSL_KEYTYPE_SLH_DSA_SHAKE_256S,
    "slh_dsa_shake_256f" => OPENSSL_KEYTYPE_SLH_DSA_SHAKE_256F,
];

foreach ($algs as $name => $type) {
    $key = openssl_pkey_new(["private_key_type" => $type]);
    $d = openssl_pkey_get_details($key);
    $raw = $d[$name];

    // all details
    $ok = openssl_pkey_get_details(openssl_pkey_new($d)) == $d;

    // private key only
    $priv = openssl_pkey_new([$name => ["priv_key" => $raw["priv_key"]]]);
    $privDetails = openssl_pkey_get_details($priv);
    $ok = $ok && $privDetails["type"] === $type;
    $ok = $ok && $privDetails[$name] === ["priv_key" => $raw["priv_key"], "pub_key" => $raw["pub_key"]];

    // public key only
    $pub = openssl_pkey_new([$name => ["pub_key" => $raw["pub_key"]]]);
    $pubDetails = openssl_pkey_get_details($pub);
    $ok = $ok && $pubDetails["type"] === $type;
    $ok = $ok && $pubDetails[$name] === ["pub_key" => $raw["pub_key"]];
    $ok = $ok && $pubDetails["key"] === $d["key"];

    echo $name, ": ", $ok ? "ok" : "failed", "\n";
}

echo "Key from file\n";
$fileDetails = openssl_pkey_get_details(openssl_pkey_get_private("file://" . __DIR__ . "/private_slh_dsa_sha2_128s.key"));
$key = openssl_pkey_new(["slh_dsa_sha2_128s" => $fileDetails["slh_dsa_sha2_128s"]]);
var_dump(openssl_pkey_get_details($key) == $fileDetails);
$pub = openssl_pkey_new(["slh_dsa_sha2_128s" => ["pub_key" => $fileDetails["slh_dsa_sha2_128s"]["pub_key"]]]);
var_dump(openssl_pkey_get_details($pub)["key"] === file_get_contents(__DIR__ . "/public_slh_dsa_sha2_128s.key"));
?>
--EXPECT--
slh_dsa_sha2_128s: ok
slh_dsa_sha2_128f: ok
slh_dsa_sha2_192s: ok
slh_dsa_sha2_192f: ok
slh_dsa_sha2_256s: ok
slh_dsa_sha2_256f: ok
slh_dsa_shake_128s: ok
slh_dsa_shake_128f: ok
slh_dsa_shake_192s: ok
slh_dsa_shake_192f: ok
slh_dsa_shake_256s: ok
slh_dsa_shake_256f: ok
Key from file
bool(true)
bool(true)
