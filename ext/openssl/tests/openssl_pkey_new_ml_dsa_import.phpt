--TEST--
openssl_pkey_new() ML-DSA key creation from raw key data
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_ML_DSA_65")) die("skip ML-DSA not available");
?>
--FILE--
<?php
$algs = [
    "ml_dsa_44" => OPENSSL_KEYTYPE_ML_DSA_44,
    "ml_dsa_65" => OPENSSL_KEYTYPE_ML_DSA_65,
    "ml_dsa_87" => OPENSSL_KEYTYPE_ML_DSA_87,
];

foreach ($algs as $name => $type) {
    $key = openssl_pkey_new(["private_key_type" => $type]);
    $d = openssl_pkey_get_details($key);
    $raw = $d[$name];

    // all details
    $ok = openssl_pkey_get_details(openssl_pkey_new($d)) == $d;

    // private key only
    $priv = openssl_pkey_new([$name => ["priv_key" => $raw["priv_key"]]]);
    $privDetails = openssl_pkey_get_details($priv);
    $ok = $ok && $privDetails["type"] === $type;
    $ok = $ok && $privDetails[$name] === ["priv_key" => $raw["priv_key"], "pub_key" => $raw["pub_key"]];

    // seed only
    $seed = openssl_pkey_new([$name => ["seed" => $raw["seed"]]]);
    $ok = $ok && openssl_pkey_get_details($seed) == $d;

    // public key only
    $pub = openssl_pkey_new([$name => ["pub_key" => $raw["pub_key"]]]);
    $pubDetails = openssl_pkey_get_details($pub);
    $ok = $ok && $pubDetails["type"] === $type;
    $ok = $ok && $pubDetails[$name] === ["pub_key" => $raw["pub_key"]];
    $ok = $ok && $pubDetails["key"] === $d["key"];

    echo $name, ": ", $ok ? "ok" : "failed", "\n";
}

echo "Key from file\n";
$fileDetails = openssl_pkey_get_details(openssl_pkey_get_private("file://" . __DIR__ . "/private_ml_dsa_65.key"));
$key = openssl_pkey_new(["ml_dsa_65" => $fileDetails["ml_dsa_65"]]);
var_dump(openssl_pkey_get_details($key) == $fileDetails);
$pub = openssl_pkey_new(["ml_dsa_65" => ["pub_key" => $fileDetails["ml_dsa_65"]["pub_key"]]]);
var_dump(openssl_pkey_get_details($pub)["key"] === file_get_contents(__DIR__ . "/public_ml_dsa_65.key"));
?>
--EXPECT--
ml_dsa_44: ok
ml_dsa_65: ok
ml_dsa_87: ok
Key from file
bool(true)
bool(true)
