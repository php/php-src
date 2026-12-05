--TEST--
openssl_pkey_get_details() SLH-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S")) die("skip SLH-DSA not available");
?>
--FILE--
<?php
function der(string $pem): string {
    return base64_decode(preg_replace('/-----[A-Z ]+-----|\s/', '', $pem));
}

$privPem = file_get_contents(__DIR__ . "/private_slh_dsa_sha2_128s.key");
$pubPem = file_get_contents(__DIR__ . "/public_slh_dsa_sha2_128s.key");

echo "Private key\n";
$d = openssl_pkey_get_details(openssl_pkey_get_private($privPem));
var_dump(array_keys($d));
var_dump($d["bits"]);
var_dump($d["type"] === OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S);
var_dump($d["key"] === $pubPem);
var_dump(array_map(fn($v) => strlen($v), $d["slh_dsa_sha2_128s"]));
var_dump(str_ends_with(der($pubPem), $d["slh_dsa_sha2_128s"]["pub_key"]));
var_dump(str_ends_with(der($privPem), $d["slh_dsa_sha2_128s"]["priv_key"]));

echo "Public key\n";
$dPub = openssl_pkey_get_details(openssl_pkey_get_public($pubPem));
var_dump(array_keys($dPub));
var_dump($dPub["bits"]);
var_dump($dPub["type"] === OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S);
var_dump($dPub["key"] === $pubPem);
var_dump(array_keys($dPub["slh_dsa_sha2_128s"]));
var_dump($dPub["slh_dsa_sha2_128s"]["pub_key"] === $d["slh_dsa_sha2_128s"]["pub_key"]);
?>
--EXPECT--
Private key
array(4) {
  [0]=>
  string(4) "bits"
  [1]=>
  string(3) "key"
  [2]=>
  string(17) "slh_dsa_sha2_128s"
  [3]=>
  string(4) "type"
}
int(256)
bool(true)
bool(true)
array(2) {
  ["priv_key"]=>
  int(64)
  ["pub_key"]=>
  int(32)
}
bool(true)
bool(true)
Public key
array(4) {
  [0]=>
  string(4) "bits"
  [1]=>
  string(3) "key"
  [2]=>
  string(17) "slh_dsa_sha2_128s"
  [3]=>
  string(4) "type"
}
int(256)
bool(true)
bool(true)
array(1) {
  [0]=>
  string(7) "pub_key"
}
bool(true)
