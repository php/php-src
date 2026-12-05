--TEST--
openssl_pkey_new() ML-DSA errors
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_ML_DSA_65")) die("skip ML-DSA not available");
?>
--FILE--
<?php
$d1 = openssl_pkey_get_details(openssl_pkey_new(["ml_dsa_44" => []]))["ml_dsa_44"];
$d2 = openssl_pkey_get_details(openssl_pkey_new(["ml_dsa_87" => []]))["ml_dsa_87"];

echo "Invalid key data\n";
var_dump(openssl_pkey_new(["ml_dsa_44" => ["pub_key" => "invalid"]]));
var_dump(openssl_pkey_new(["ml_dsa_44" => ["priv_key" => "invalid"]]));
var_dump(openssl_pkey_new(["ml_dsa_44" => ["pub_key" => $d1["pub_key"] . "x"]]));
var_dump(openssl_pkey_new(["ml_dsa_44" => ["priv_key" => substr($d1["priv_key"], 1)]]));
var_dump(openssl_pkey_new(["ml_dsa_44" => ["priv_key" => ""]]));
var_dump(openssl_pkey_new(["ml_dsa_44" => ["pub_key" => 123]]));

echo "Ignored key data\n";
$key = openssl_pkey_new(["ml_dsa_44" => ["priv_key" => null, "pub_key" => $d1["pub_key"]]]);
$details = openssl_pkey_get_details($key)["ml_dsa_44"];
var_dump($details["pub_key"] === $d1["pub_key"], isset($details["priv_key"]));
$key = openssl_pkey_new(["ml_dsa_44" => ["priv_key" => $d1["priv_key"], "pub_key" => ""]]);
$details = openssl_pkey_get_details($key)["ml_dsa_44"];
var_dump($details["priv_key"] === $d1["priv_key"]);

echo "Key data by reference
";
$data = ["priv_key" => $d1["priv_key"]];
$ref = &$data["priv_key"];
$refDetails = openssl_pkey_get_details(openssl_pkey_new(["ml_dsa_44" => $data]));
var_dump($refDetails["ml_dsa_44"]["pub_key"] === $d1["pub_key"]);

echo "Key data of different algorithm\n";
var_dump(openssl_pkey_new(["ml_dsa_44" => ["pub_key" => $d2["pub_key"]]]));
var_dump(openssl_pkey_new(["ml_dsa_44" => ["priv_key" => $d2["priv_key"]]]));

echo "Invalid seed\n";
var_dump(openssl_pkey_new(["ml_dsa_44" => ["seed" => "invalid"]]));

echo "Mismatched key data\n";
$d3 = openssl_pkey_get_details(openssl_pkey_new(["ml_dsa_44" => []]))["ml_dsa_44"];
var_dump(openssl_pkey_new(["ml_dsa_44" => ["priv_key" => $d3["priv_key"]] + $d1]));
var_dump(openssl_pkey_new(["ml_dsa_44" => ["pub_key" => $d3["pub_key"]] + $d1]));
var_dump(openssl_pkey_new(["ml_dsa_44" => ["priv_key" => $d1["priv_key"], "pub_key" => $d3["pub_key"]]]));

echo "Key data not in array\n";
$key = openssl_pkey_new(["ml_dsa_44" => $d1["priv_key"], "config" => __DIR__ . "/openssl.cnf"]);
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
Key data by reference
bool(true)
Key data of different algorithm
bool(false)
bool(false)
Invalid seed
bool(false)
Mismatched key data
bool(false)
bool(false)
bool(false)
Key data not in array
bool(true)
