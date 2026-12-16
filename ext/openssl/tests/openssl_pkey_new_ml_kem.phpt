--TEST--
openssl_pkey_new() ML-KEM key generation
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_ML_KEM_768")) die("skip ML-KEM not available");
?>
--FILE--
<?php
$algs = [
    "ml_kem_512" => [OPENSSL_KEYTYPE_ML_KEM_512, 800, 1632],
    "ml_kem_768" => [OPENSSL_KEYTYPE_ML_KEM_768, 1184, 2400],
    "ml_kem_1024" => [OPENSSL_KEYTYPE_ML_KEM_1024, 1568, 3168],
];

foreach ($algs as $name => [$type, $pubLen, $privLen]) {
    echo $name, "\n";

    $key = openssl_pkey_new(["private_key_type" => $type, "private_key_bits" => 512]);
    var_dump($key instanceof OpenSSLAsymmetricKey);
    $d = openssl_pkey_get_details($key);
    var_dump($d["type"] === $type);
    var_dump(strlen($d[$name]["pub_key"]) === $pubLen);
    var_dump(strlen($d[$name]["priv_key"]) === $privLen);

    // generation using the array without key data
    $d2 = openssl_pkey_get_details(openssl_pkey_new([$name => []]));
    var_dump($d2["type"] === $type);
    var_dump(strlen($d2[$name]["priv_key"]) === $privLen);
    var_dump($d2[$name]["pub_key"] !== $d[$name]["pub_key"]);
}
?>
--EXPECT--
ml_kem_512
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
ml_kem_768
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
ml_kem_1024
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
