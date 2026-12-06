--TEST--
openssl_pkey_encapsulate() and openssl_pkey_decapsulate() with RSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (OPENSSL_VERSION_NUMBER < 0x30000000) die("skip Requires OpenSSL >= 3.0");
?>
--FILE--
<?php

$priv = openssl_pkey_new(['private_key_type' => OPENSSL_KEYTYPE_RSA, 'private_key_bits' => 2048]);
$pub = openssl_pkey_get_public(openssl_pkey_get_details($priv)['key']);

$result = openssl_pkey_encapsulate($pub);
var_dump($result instanceof Openssl\EncapsulationResult);
var_dump(strlen($result->ciphertext) > 0, strlen($result->sharedSecret) > 0);
var_dump(openssl_pkey_decapsulate($priv, $result->ciphertext) === $result->sharedSecret);

$result2 = openssl_pkey_encapsulate($priv);
var_dump(openssl_pkey_decapsulate($priv, $result2->ciphertext) === $result2->sharedSecret);

var_dump(openssl_pkey_decapsulate($pub, $result->ciphertext));

?>
--EXPECTF--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)

Warning: openssl_pkey_decapsulate(): Argument #1 ($private_key) does not contain a private key in %s on line %d
bool(false)
