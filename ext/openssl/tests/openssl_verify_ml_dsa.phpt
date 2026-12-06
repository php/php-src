--TEST--
openssl_verify() ML-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_ML_DSA_65")) die("skip ML-DSA not available");
?>
--FILE--
<?php
$data = file_get_contents(__DIR__ . "/pq_signature_data.txt");
$signature = base64_decode(file_get_contents(__DIR__ . "/ml_dsa_65.sig"));
$pubFile = "file://" . __DIR__ . "/public_ml_dsa_65.key";

echo "Signature created by openssl pkeyutl\n";
var_dump(openssl_verify($data, $signature, $pubFile, 0));
var_dump(openssl_verify($data . "x", $signature, $pubFile, 0));
$invalidSignature = $signature;
$invalidSignature[10] = $invalidSignature[10] ^ "\x01";
var_dump(openssl_verify($data, $invalidSignature, $pubFile, 0));
var_dump(openssl_verify($data, substr($signature, 1), $pubFile, 0));
var_dump(openssl_verify($data, "", $pubFile, 0));

echo "Explicit digest\n";
var_dump(openssl_verify($data, $signature, $pubFile, "sha256"));

echo "Public key created from raw key data\n";
$pubRaw = openssl_pkey_get_details(openssl_pkey_get_public($pubFile))["ml_dsa_65"]["pub_key"];
$pubKey = openssl_pkey_new(["ml_dsa_65" => ["pub_key" => $pubRaw]]);
var_dump(openssl_verify($data, $signature, $pubKey, 0));

echo "Different key\n";
$otherKey = openssl_pkey_new(["private_key_type" => OPENSSL_KEYTYPE_ML_DSA_65]);
var_dump(openssl_verify($data, $signature, openssl_pkey_get_details($otherKey)["key"], 0));

echo "Different algorithm\n";
$otherAlgKey = openssl_pkey_new(["private_key_type" => OPENSSL_KEYTYPE_ML_DSA_44]);
var_dump(openssl_verify($data, $signature, openssl_pkey_get_details($otherAlgKey)["key"], 0));

echo "Signatures of created keys\n";
$algs = [
    "ml_dsa_44" => OPENSSL_KEYTYPE_ML_DSA_44,
    "ml_dsa_65" => OPENSSL_KEYTYPE_ML_DSA_65,
    "ml_dsa_87" => OPENSSL_KEYTYPE_ML_DSA_87,
];
foreach ($algs as $name => $type) {
    $key = openssl_pkey_new(["private_key_type" => $type]);
    $d = openssl_pkey_get_details($key);
    $raw = $d[$name];
    $otherPubKey = openssl_pkey_get_details(openssl_pkey_new(["private_key_type" => $type]))["key"];
    $pubKeys = [
        "pem" => $d["key"],
        "raw" => openssl_pkey_new([$name => ["pub_key" => $raw["pub_key"]]]),
    ];
    $privKeys = [
        "generated" => $key,
        "details" => openssl_pkey_new($d),
        "priv_key" => openssl_pkey_new([$name => ["priv_key" => $raw["priv_key"]]]),
        "seed" => openssl_pkey_new([$name => ["seed" => $raw["seed"]]]),
    ];
    $ok = true;
    foreach ($privKeys as $privKey) {
        $ok = $ok && openssl_sign($data, $sig, $privKey, 0);
        foreach ($pubKeys as $pubKey) {
            $ok = $ok && openssl_verify($data, $sig, $pubKey, 0) === 1;
            $ok = $ok && openssl_verify($data . "x", $sig, $pubKey, 0) === 0;
        }
        $ok = $ok && openssl_verify($data, $sig, $otherPubKey, 0) === 0;
    }
    echo $name, ": ", $ok ? "ok" : "failed", "\n";
}
?>
--EXPECT--
Signature created by openssl pkeyutl
int(1)
int(0)
int(0)
int(0)
int(0)
Explicit digest
int(-1)
Public key created from raw key data
int(1)
Different key
int(0)
Different algorithm
int(0)
Signatures of created keys
ml_dsa_44: ok
ml_dsa_65: ok
ml_dsa_87: ok
