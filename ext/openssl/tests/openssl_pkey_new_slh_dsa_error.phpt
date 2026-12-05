--TEST--
openssl_pkey_new() SLH-DSA errors
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S")) die("skip SLH-DSA not available");
?>
--FILE--
<?php
$d1 = openssl_pkey_get_details(openssl_pkey_new(["slh_dsa_sha2_128s" => []]))["slh_dsa_sha2_128s"];
$d2 = openssl_pkey_get_details(openssl_pkey_new(["slh_dsa_sha2_192s" => []]))["slh_dsa_sha2_192s"];

echo "Invalid key data\n";
var_dump(openssl_pkey_new(["slh_dsa_sha2_128s" => ["pub_key" => "invalid"]]));
var_dump(openssl_pkey_new(["slh_dsa_sha2_128s" => ["priv_key" => "invalid"]]));
var_dump(openssl_pkey_new(["slh_dsa_sha2_128s" => ["pub_key" => $d1["pub_key"] . "x"]]));
var_dump(openssl_pkey_new(["slh_dsa_sha2_128s" => ["priv_key" => substr($d1["priv_key"], 1)]]));
var_dump(openssl_pkey_new(["slh_dsa_sha2_128s" => ["priv_key" => ""]]));
var_dump(openssl_pkey_new(["slh_dsa_sha2_128s" => ["pub_key" => 123]]));

echo "Ignored key data\n";
$key = openssl_pkey_new(["slh_dsa_sha2_128s" => ["priv_key" => null, "pub_key" => $d1["pub_key"]]]);
$details = openssl_pkey_get_details($key)["slh_dsa_sha2_128s"];
var_dump($details["pub_key"] === $d1["pub_key"], isset($details["priv_key"]));
$key = openssl_pkey_new(["slh_dsa_sha2_128s" => ["priv_key" => $d1["priv_key"], "pub_key" => ""]]);
$details = openssl_pkey_get_details($key)["slh_dsa_sha2_128s"];
var_dump($details["priv_key"] === $d1["priv_key"]);

echo "Unsupported seed\n";
var_dump(openssl_pkey_new(["slh_dsa_sha2_128s" => ["seed" => str_repeat("a", 48)]]));

echo "Key data by reference
";
$data = ["priv_key" => $d1["priv_key"]];
$ref = &$data["priv_key"];
$refDetails = openssl_pkey_get_details(openssl_pkey_new(["slh_dsa_sha2_128s" => $data]));
var_dump($refDetails["slh_dsa_sha2_128s"]["pub_key"] === $d1["pub_key"]);

echo "Key data of different algorithm\n";
var_dump(openssl_pkey_new(["slh_dsa_sha2_128s" => ["pub_key" => $d2["pub_key"]]]));
var_dump(openssl_pkey_new(["slh_dsa_sha2_128s" => ["priv_key" => $d2["priv_key"]]]));

echo "Key data not in array\n";
$key = openssl_pkey_new(["slh_dsa_sha2_128s" => $d1["priv_key"], "config" => __DIR__ . "/openssl.cnf"]);
var_dump(openssl_pkey_get_details($key)["type"] === OPENSSL_KEYTYPE_RSA);
?>
--EXPECT--
Invalid key data
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
Ignored key data
bool(true)
bool(false)
bool(true)
Unsupported seed
bool(false)
Key data by reference
bool(true)
Key data of different algorithm
bool(false)
bool(false)
Key data not in array
bool(true)
