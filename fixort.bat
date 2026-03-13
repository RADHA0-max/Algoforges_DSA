tar -xf "ort118.zip"
xcopy /E /Y "onnxruntime-win-x64-1.18.0\include\*" "onnxruntime\include\"
xcopy /Y "onnxruntime-win-x64-1.18.0\lib\*" "onnxruntime\lib\"
