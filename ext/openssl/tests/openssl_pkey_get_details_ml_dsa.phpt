--TEST--
openssl_pkey_get_details() ML-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_ML_DSA_65")) die("skip ML-DSA not available");
?>
--FILE--
<?php
function der(string $pem): string {
    return base64_decode(preg_replace('/-----[A-Z ]+-----|\s/', '', $pem));
}

$privPem = file_get_contents(__DIR__ . "/private_ml_dsa_65.key");
$pubPem = file_get_contents(__DIR__ . "/public_ml_dsa_65.key");

echo "Private key\n";
$d = openssl_pkey_get_details(openssl_pkey_get_private($privPem));
var_dump(array_keys($d));
var_dump($d["bits"]);
var_dump($d["type"] === OPENSSL_KEYTYPE_ML_DSA_65);
var_dump($d["key"] === $pubPem);
var_dump(array_map(fn($v) => strlen($v), $d["ml_dsa_65"]));
var_dump(str_ends_with(der($pubPem), $d["ml_dsa_65"]["pub_key"]));
var_dump(str_ends_with(der($privPem), $d["ml_dsa_65"]["priv_key"]));
var_dump(str_contains(der($privPem), $d["ml_dsa_65"]["seed"]));

echo "Private key without seed\n";
$noSeed = openssl_pkey_new(["ml_dsa_65" => ["priv_key" => $d["ml_dsa_65"]["priv_key"]]]);
var_dump(array_keys(openssl_pkey_get_details($noSeed)["ml_dsa_65"]));

echo "Public key\n";
$dPub = openssl_pkey_get_details(openssl_pkey_get_public($pubPem));
var_dump(array_keys($dPub));
var_dump($dPub["bits"]);
var_dump($dPub["type"] === OPENSSL_KEYTYPE_ML_DSA_65);
var_dump($dPub["key"] === $pubPem);
var_dump(array_keys($dPub["ml_dsa_65"]));
var_dump($dPub["ml_dsa_65"]["pub_key"] === $d["ml_dsa_65"]["pub_key"]);
?>
--EXPECT--
Private key
array(4) {
  [0]=>
  string(4) "bits"
  [1]=>
  string(3) "key"
  [2]=>
  string(9) "ml_dsa_65"
  [3]=>
  string(4) "type"
}
int(15616)
bool(true)
bool(true)
array(3) {
  ["priv_key"]=>
  int(4032)
  ["pub_key"]=>
  int(1952)
  ["seed"]=>
  int(32)
}
bool(true)
bool(true)
bool(true)
Private key without seed
array(2) {
  [0]=>
  string(8) "priv_key"
  [1]=>
  string(7) "pub_key"
}
Public key
array(4) {
  [0]=>
  string(4) "bits"
  [1]=>
  string(3) "key"
  [2]=>
  string(9) "ml_dsa_65"
  [3]=>
  string(4) "type"
}
int(15616)
bool(true)
bool(true)
array(1) {
  [0]=>
  string(7) "pub_key"
}
bool(true)
