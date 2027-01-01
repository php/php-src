--TEST--
openssl_pkey_encapsulate() and openssl_pkey_decapsulate() with unsupported keys and invalid arguments
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (OPENSSL_VERSION_NUMBER < 0x30000000) die("skip Requires OpenSSL >= 3.0");
if (!defined("OPENSSL_KEYTYPE_ED25519")) die("skip Requires Ed25519 support");
?>
--FILE--
<?php

// Ed25519 is a signature algorithm and has no KEM.
$key = openssl_pkey_new(['private_key_type' => OPENSSL_KEYTYPE_ED25519]);
var_dump(openssl_pkey_encapsulate($key));
var_dump(openssl_pkey_decapsulate($key, str_repeat("a", 32)));

try {
    openssl_pkey_encapsulate("not a key");
} catch (TypeError $e) {
    echo $e->getMessage(), "\n";
}
try {
    openssl_pkey_decapsulate($key, []);
} catch (TypeError $e) {
    echo $e->getMessage(), "\n";
}

?>
--EXPECTF--
Warning: openssl_pkey_encapsulate(): Key encapsulation failed in %s on line %d
bool(false)

Warning: openssl_pkey_decapsulate(): Key decapsulation failed in %s on line %d
bool(false)
openssl_pkey_encapsulate(): Argument #1 ($public_key) must be of type OpenSSLAsymmetricKey, string given
openssl_pkey_decapsulate(): Argument #2 ($ciphertext) must be of type string, array given
