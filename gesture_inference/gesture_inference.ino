#include <Wire.h>
#include <TensorFlowLite_ESP32.h>
// Include your exported model
#include "gesture_model.h" 

// TensorFlow Lite Micro libraries
#include "tensorflow/lite/micro/all_ops_resolver.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include <tensorflow/lite/micro/micro_error_reporter.h>

// ==========================================
// MPU6500 / MPU6050 GLOBALS (Direct I2C)
// ==========================================
const int MPU_ADDR = 0x68; 
int16_t AcX, AcY, AcZ, Tmp, GyX, GyY, GyZ;

// ==========================================
// TENSORFLOW LITE GLOBALS
// ==========================================
tflite::ErrorReporter* error_reporter = nullptr; 
const tflite::Model* model = nullptr;
tflite::MicroInterpreter* interpreter = nullptr;
TfLiteTensor* input = nullptr;
TfLiteTensor* output = nullptr;

// Allocate memory for the model's tensors. (Increase to 16*1024 if it fails allocate)
constexpr int kTensorArenaSize = 16 * 1024; 
uint8_t tensor_arena[kTensorArenaSize];

// ==========================================
// GESTURE SETTINGS
// ==========================================
const int NUM_SAMPLES = 50;  // Matches your training window size
const int NUM_FEATURES = 6;  // ax, ay, az, gx, gy, gz

// Total number of output nodes/classes your model predicts
const int NUM_CLASSES = 4;   
const char* CLASSES[NUM_CLASSES] = {"A", "B", "C", "D"}; // Replace with your actual target letters

void setup() {
  Serial.begin(115200);
  while (!Serial);

  // 1. Initialize MPU6500 via Direct I2C (Pins 21 & 22)
  Wire.begin(21, 22); 
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);  // PWR_MGMT_1 register
  Wire.write(0);     // Wake up the MPU
  Wire.endTransmission(true);
  Serial.println("MPU6500 Initialized via I2C");

  // 2. Initialize TensorFlow Lite
  model = tflite::GetModel(gesture_model_tflite);
  if (model->version() != TFLITE_SCHEMA_VERSION) {
    Serial.println("Model schema mismatch!");
    while (1);
  }

  // Pulls in all standard TFLite operations
  static tflite::AllOpsResolver resolver;

  // Set up the error reporter
  static tflite::MicroErrorReporter micro_error_reporter;
  error_reporter = &micro_error_reporter;

  // Build the interpreter
  static tflite::MicroInterpreter static_interpreter(
      model, resolver, tensor_arena, kTensorArenaSize, error_reporter);
  interpreter = &static_interpreter;
  
  // Allocate memory
  TfLiteStatus allocate_status = interpreter->AllocateTensors();
  if (allocate_status != kTfLiteOk) {
    Serial.println("AllocateTensors() failed");
    while (1);
  }

  // Assign input/output pointers
  input = interpreter->input(0);
  output = interpreter->output(0);
  
  Serial.println("TensorFlow Lite Initialized. Waiting for gesture paths...");
}

void loop() {
  // 1. Collect a complete window of data
  for (int i = 0; i < NUM_SAMPLES; i++) {
    
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B); // Start with register 0x3B (ACCEL_XOUT_H)
    Wire.endTransmission(false); 
    
    Wire.requestFrom(MPU_ADDR, 14, true); // Request 14 registers
    
    if (Wire.available() == 14) {
      AcX = (Wire.read() << 8 | Wire.read()); 
      AcY = (Wire.read() << 8 | Wire.read()); 
      AcZ = (Wire.read() << 8 | Wire.read()); 
      Tmp = (Wire.read() << 8 | Wire.read()); // Read and ignore temperature
      GyX = (Wire.read() << 8 | Wire.read()); 
      GyY = (Wire.read() << 8 | Wire.read()); 
      GyZ = (Wire.read() << 8 | Wire.read()); 
      
      // Basic sensor scaling matching standard MPU units
      float ax = (AcX / 16384.0) * 9.81;
      float ay = (AcY / 16384.0) * 9.81;
      float az = (AcZ / 16384.0) * 9.81;

      float gx = GyX / 131.0;
      float gy = GyY / 131.0;
      float gz = GyZ / 131.0;

      // Flatten structural matrix into the 1D input tensor array
      int tensor_index = i * NUM_FEATURES;

      input->data.f[tensor_index + 0] = ax;
      input->data.f[tensor_index + 1] = ay;
      input->data.f[tensor_index + 2] = az;
      input->data.f[tensor_index + 3] = gx;
      input->data.f[tensor_index + 4] = gy;
      input->data.f[tensor_index + 5] = gz;
    }
    
    // Maintain the exact timestamp frequency used during training data collection
    delay(20); 
  }

  // 2. Run Inference on the collected window array
  TfLiteStatus invoke_status = interpreter->Invoke();
  if (invoke_status != kTfLiteOk) {
    Serial.println("Invoke failed!");
    return;
  }

  // 3. Find the output class index with highest confidence score
  int max_index = 0;
  float max_probability = 0.0;

  for (int c = 0; c < NUM_CLASSES; c++) {
    float current_probability = output->data.f[c];
    if (current_probability > max_probability) {
      max_probability = current_probability;
      max_index = c;
    }
  }

  // 4. Print the result if it passes our threshold criteria
  if (max_probability > 0.75) { 
    Serial.print("Detected Gesture: ");
    Serial.print(CLASSES[max_index]);
    Serial.print(" (Confidence: ");
    Serial.print(max_probability * 100, 1);
    Serial.println("%)");
  } else {
    Serial.println("Gesture uncertain (Low confidence profile)");
  }

  // Add a small cool-down delay so it doesn't instantly re-trigger 
  delay(1000);
}