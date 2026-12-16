--TEST--
openssl_sign() SLH-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S")) die("skip SLH-DSA not available");
?>
--FILE--
<?php
$algs = [
    "slh_dsa_sha2_128f" => [OPENSSL_KEYTYPE_SLH_DSA_SHA2_128F, 17088],
    "slh_dsa_sha2_192f" => [OPENSSL_KEYTYPE_SLH_DSA_SHA2_192F, 35664],
    "slh_dsa_sha2_256f" => [OPENSSL_KEYTYPE_SLH_DSA_SHA2_256F, 49856],
    "slh_dsa_shake_128f" => [OPENSSL_KEYTYPE_SLH_DSA_SHAKE_128F, 17088],
    "slh_dsa_shake_192f" => [OPENSSL_KEYTYPE_SLH_DSA_SHAKE_192F, 35664],
    "slh_dsa_shake_256f" => [OPENSSL_KEYTYPE_SLH_DSA_SHAKE_256F, 49856],
];
$data = "Testing openssl_sign() with SLH-DSA";

foreach ($algs as $name => [$type, $sigLen]) {
    echo $name, "\n";
    $key = openssl_pkey_new(["private_key_type" => $type]);
    $pubKey = openssl_pkey_get_public(openssl_pkey_get_details($key)["key"]);

    var_dump(openssl_sign($data, $signature, $key, 0));
    var_dump(strlen($signature) === $sigLen);
    var_dump(openssl_verify($data, $signature, $pubKey, 0));

    // the signature is randomized by default
    var_dump(openssl_sign($data, $signature2, $key, 0));
    var_dump($signature !== $signature2);
    var_dump(openssl_verify($data, $signature2, $pubKey, 0));
}

echo "Key from file\n";
$key = openssl_pkey_get_private("file://" . __DIR__ . "/private_slh_dsa_sha2_128s.key");
var_dump(openssl_sign($data, $signature, $key, 0));
var_dump(openssl_verify($data, $signature, "file://" . __DIR__ . "/public_slh_dsa_sha2_128s.key", 0));

echo "Explicit digest\n";
var_dump(openssl_sign($data, $signature, $key, "sha256"));
var_dump(openssl_sign($data, $signature, $key, OPENSSL_ALGO_SHA512));

echo "Public key\n";
var_dump(openssl_sign($data, $signature, "file://" . __DIR__ . "/public_slh_dsa_sha2_128s.key", 0));
?>
--EXPECTF--
slh_dsa_sha2_128f
bool(true)
bool(true)
int(1)
bool(true)
bool(true)
int(1)
slh_dsa_sha2_192f
bool(true)
bool(true)
int(1)
bool(true)
bool(true)
int(1)
slh_dsa_sha2_256f
bool(true)
bool(true)
int(1)
bool(true)
bool(true)
int(1)
slh_dsa_shake_128f
bool(true)
bool(true)
int(1)
bool(true)
bool(true)
int(1)
slh_dsa_shake_192f
bool(true)
bool(true)
int(1)
bool(true)
bool(true)
int(1)
slh_dsa_shake_256f
bool(true)
bool(true)
int(1)
bool(true)
bool(true)
int(1)
Key from file
bool(true)
int(1)
Explicit digest
bool(false)
bool(false)
Public key

Warning: openssl_sign(): Supplied key param cannot be coerced into a private key in %s on line %d
bool(false)
