--TEST--
openssl_pkey_encapsulate() and openssl_pkey_decapsulate() with ML-KEM
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (OPENSSL_VERSION_NUMBER < 0x30500000) die("skip Requires OpenSSL >= 3.5");
?>
--FILE--
<?php

$keys = [
    512 => ['-----BEGIN PRIVATE KEY-----
MFQCAQAwCwYJYIZIAWUDBAQBBEKAQCAfPPYYBITyNLB+jJoMDk/CbuPVVKLRt9KJ
CowL+NCJ254TMjsNCFbXqNza4aterQuBq0aA4sdWAIPsh4NhspU=
-----END PRIVATE KEY-----', 768],
    768 => ['-----BEGIN PRIVATE KEY-----
MFQCAQAwCwYJYIZIAWUDBAQCBEKAQI6JWPhIn0JavNQrUUWy9vSrTEaqUjaf4Red
4co4zUmU81bpYD/xlR8GIQmnm+6T3DAs1RiPE9PooHEIdZ0aCZ4=
-----END PRIVATE KEY-----', 1088],
    1024 => ['-----BEGIN PRIVATE KEY-----
MFQCAQAwCwYJYIZIAWUDBAQDBEKAQGVfSQEygV+RJxAZgv/2ToW073D34WvzhBOw
RmUTmnysib/UkaZxd8JfyjJvnDW/j+eMNIfZhWd1UHJKwdfId8I=
-----END PRIVATE KEY-----', 1568],
];

foreach ($keys as $name => [$pem, $ct_len]) {
    echo "ML-KEM-$name\n";
    $priv = openssl_pkey_get_private($pem);
    $pub = openssl_pkey_get_public(openssl_pkey_get_details($priv)['key']);

    $result = openssl_pkey_encapsulate($pub);
    var_dump($result instanceof Openssl\EncapsulationResult);
    var_dump(strlen($result->ciphertext) === $ct_len);
    var_dump(strlen($result->sharedSecret));
    var_dump(openssl_pkey_decapsulate($priv, $result->ciphertext) === $result->sharedSecret);

    // A private key contains the public key and can be used to encapsulate.
    $result2 = openssl_pkey_encapsulate($priv);
    var_dump(openssl_pkey_decapsulate($priv, $result2->ciphertext) === $result2->sharedSecret);
    var_dump($result2->sharedSecret !== $result->sharedSecret);

    // Implicit rejection: a modified ciphertext of the right length gives a different secret.
    $tampered = $result->ciphertext;
    $tampered[0] = chr(ord($tampered[0]) ^ 1);
    $other = openssl_pkey_decapsulate($priv, $tampered);
    var_dump(is_string($other), strlen($other), $other !== $result->sharedSecret);

    // A ciphertext of the wrong length fails.
    var_dump(openssl_pkey_decapsulate($priv, substr($result->ciphertext, 1)));
    var_dump(openssl_pkey_decapsulate($priv, ''));

    // A public key cannot decapsulate.
    var_dump(openssl_pkey_decapsulate($pub, $result->ciphertext));
}

?>
--EXPECTF--
ML-KEM-512
bool(true)
bool(true)
int(32)
bool(true)
bool(true)
bool(true)
bool(true)
int(32)
bool(true)

Warning: openssl_pkey_decapsulate(): Key decapsulation failed in %s on line %d
bool(false)

Warning: openssl_pkey_decapsulate(): Key decapsulation failed in %s on line %d
bool(false)

Warning: openssl_pkey_decapsulate(): Argument #1 ($private_key) does not contain a private key in %s on line %d
bool(false)
ML-KEM-768
bool(true)
bool(true)
int(32)
bool(true)
bool(true)
bool(true)
bool(true)
int(32)
bool(true)

Warning: openssl_pkey_decapsulate(): Key decapsulation failed in %s on line %d
bool(false)

Warning: openssl_pkey_decapsulate(): Key decapsulation failed in %s on line %d
bool(false)

Warning: openssl_pkey_decapsulate(): Argument #1 ($private_key) does not contain a private key in %s on line %d
bool(false)
ML-KEM-1024
bool(true)
bool(true)
int(32)
bool(true)
bool(true)
bool(true)
bool(true)
int(32)
bool(true)

Warning: openssl_pkey_decapsulate(): Key decapsulation failed in %s on line %d
bool(false)

Warning: openssl_pkey_decapsulate(): Key decapsulation failed in %s on line %d
bool(false)

Warning: openssl_pkey_decapsulate(): Argument #1 ($private_key) does not contain a private key in %s on line %d
bool(false)
