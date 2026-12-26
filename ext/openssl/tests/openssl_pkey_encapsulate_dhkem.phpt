--TEST--
openssl_pkey_encapsulate() and openssl_pkey_decapsulate() with EC and X25519 keys (DHKEM)
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (OPENSSL_VERSION_NUMBER < 0x30200000) die("skip Requires OpenSSL >= 3.2");
if (!defined("OPENSSL_KEYTYPE_X25519")) die("skip Requires X25519 support");
?>
--FILE--
<?php

$options = [
    'EC' => ['private_key_type' => OPENSSL_KEYTYPE_EC, 'curve_name' => 'prime256v1'],
    'X25519' => ['private_key_type' => OPENSSL_KEYTYPE_X25519],
];

foreach ($options as $name => $opts) {
    echo "$name\n";
    $priv = openssl_pkey_new($opts);
    $pub = openssl_pkey_get_public(openssl_pkey_get_details($priv)['key']);

    $result = openssl_pkey_encapsulate($pub);
    var_dump($result instanceof Openssl\EncapsulationResult);
    var_dump(strlen($result->ciphertext) > 0, strlen($result->sharedSecret) > 0);
    var_dump(openssl_pkey_decapsulate($priv, $result->ciphertext) === $result->sharedSecret);

    $result2 = openssl_pkey_encapsulate($priv);
    var_dump(openssl_pkey_decapsulate($priv, $result2->ciphertext) === $result2->sharedSecret);

    var_dump(openssl_pkey_decapsulate($pub, $result->ciphertext));
}

?>
--EXPECTF--
EC
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)

Warning: openssl_pkey_decapsulate(): Argument #1 ($private_key) does not contain a private key in %s on line %d
bool(false)
X25519
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)

Warning: openssl_pkey_decapsulate(): Argument #1 ($private_key) does not contain a private key in %s on line %d
bool(false)
