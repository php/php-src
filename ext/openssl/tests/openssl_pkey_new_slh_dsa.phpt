--TEST--
openssl_pkey_new() SLH-DSA key generation
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S")) die("skip SLH-DSA not available");
?>
--FILE--
<?php
$algs = [
    "slh_dsa_sha2_128s" => [OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S, 32, 64],
    "slh_dsa_sha2_128f" => [OPENSSL_KEYTYPE_SLH_DSA_SHA2_128F, 32, 64],
    "slh_dsa_sha2_192s" => [OPENSSL_KEYTYPE_SLH_DSA_SHA2_192S, 48, 96],
    "slh_dsa_sha2_192f" => [OPENSSL_KEYTYPE_SLH_DSA_SHA2_192F, 48, 96],
    "slh_dsa_sha2_256s" => [OPENSSL_KEYTYPE_SLH_DSA_SHA2_256S, 64, 128],
    "slh_dsa_sha2_256f" => [OPENSSL_KEYTYPE_SLH_DSA_SHA2_256F, 64, 128],
    "slh_dsa_shake_128s" => [OPENSSL_KEYTYPE_SLH_DSA_SHAKE_128S, 32, 64],
    "slh_dsa_shake_128f" => [OPENSSL_KEYTYPE_SLH_DSA_SHAKE_128F, 32, 64],
    "slh_dsa_shake_192s" => [OPENSSL_KEYTYPE_SLH_DSA_SHAKE_192S, 48, 96],
    "slh_dsa_shake_192f" => [OPENSSL_KEYTYPE_SLH_DSA_SHAKE_192F, 48, 96],
    "slh_dsa_shake_256s" => [OPENSSL_KEYTYPE_SLH_DSA_SHAKE_256S, 64, 128],
    "slh_dsa_shake_256f" => [OPENSSL_KEYTYPE_SLH_DSA_SHAKE_256F, 64, 128],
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
slh_dsa_sha2_128s
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_sha2_128f
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_sha2_192s
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_sha2_192f
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_sha2_256s
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_sha2_256f
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_shake_128s
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_shake_128f
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_shake_192s
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_shake_192f
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_shake_256s
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
slh_dsa_shake_256f
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
