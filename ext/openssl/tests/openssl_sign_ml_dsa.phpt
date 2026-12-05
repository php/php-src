--TEST--
openssl_sign() ML-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_ML_DSA_65")) die("skip ML-DSA not available");
?>
--FILE--
<?php
$algs = [
    "ml_dsa_44" => [OPENSSL_KEYTYPE_ML_DSA_44, 2420],
    "ml_dsa_65" => [OPENSSL_KEYTYPE_ML_DSA_65, 3309],
    "ml_dsa_87" => [OPENSSL_KEYTYPE_ML_DSA_87, 4627],
];
$data = "Testing openssl_sign() with ML-DSA";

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
$key = openssl_pkey_get_private("file://" . __DIR__ . "/private_ml_dsa_65.key");
var_dump(openssl_sign($data, $signature, $key, 0));
var_dump(openssl_verify($data, $signature, "file://" . __DIR__ . "/public_ml_dsa_65.key", 0));

echo "Explicit digest\n";
var_dump(openssl_sign($data, $signature, $key, "sha256"));
var_dump(openssl_sign($data, $signature, $key, OPENSSL_ALGO_SHA512));

echo "Public key\n";
var_dump(openssl_sign($data, $signature, "file://" . __DIR__ . "/public_ml_dsa_65.key", 0));
?>
--EXPECTF--
ml_dsa_44
bool(true)
bool(true)
int(1)
bool(true)
bool(true)
int(1)
ml_dsa_65
bool(true)
bool(true)
int(1)
bool(true)
bool(true)
int(1)
ml_dsa_87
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
