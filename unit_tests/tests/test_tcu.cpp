/*
 * @file	test_tcu.cpp
 *
 * @date Oct 24, 2025
 * @author David Holdeman, (c) 2025
*/

#include "gear_controller.h"
#include "pch.h"
#include "tc_4.h"
#include "tc_4l6x.h"

void blipGearControllerPin(EngineTestHelper* eth, brain_pin_e pin, int time) {
	engine->gearController->update();
	// Close switch/button
	setMockState(pin, false);
	engine->gearController->update();

	// update gearController every ms
	for (int i = 0; i < time; i = i+1000) {
		eth->moveTimeForwardAndInvokeEventsUs(minI(time - i, 1000));
		engine->gearController->update();
	}
	// And release
	setMockState(pin, true);
	engine->gearController->update();
}

TEST(tcu, testButtonshift) {
	EngineTestHelper eth(engine_type_e::TCU_4R70W);
	engineConfiguration->gearControllerMode = GearControllerMode::ButtonShift;
	initGearController();

	// pinMode is PI_PULLUP, so true = off
	setMockState(engineConfiguration->tcuUpshiftButtonPin, true);
	setMockState(engineConfiguration->tcuDownshiftButtonPin, true);

	ASSERT_NE(nullptr, engine->gearController);
	ASSERT_EQ(NEUTRAL, engine->gearController->getDesiredGear());

	// Press upshift button for 200ms
	blipGearControllerPin(&eth, engineConfiguration->tcuUpshiftButtonPin, 200000);

	// and now a bounce
	eth.moveTimeForwardAndInvokeEventsUs(20);
	blipGearControllerPin(&eth, engineConfiguration->tcuUpshiftButtonPin, 20);

	ASSERT_EQ(GEAR_1, engine->gearController->getDesiredGear());

	// Wait 500ms
	eth.moveTimeForwardAndInvokeEventsUs(500000);
	// Press upshift button for 200ms
	blipGearControllerPin(&eth, engineConfiguration->tcuUpshiftButtonPin, 200000);

	ASSERT_EQ(GEAR_2, engine->gearController->getDesiredGear());

	// Wait 500ms
	eth.moveTimeForwardAndInvokeEventsUs(500000);
	// Press upshift button for 1ms
	blipGearControllerPin(&eth, engineConfiguration->tcuUpshiftButtonPin, 1000);

	ASSERT_EQ(GEAR_3, engine->gearController->getDesiredGear());

	// Wait 500ms
	eth.moveTimeForwardAndInvokeEventsUs(500000);
	// Press upshift button for 3s
	blipGearControllerPin(&eth, engineConfiguration->tcuUpshiftButtonPin, 3000000);

	ASSERT_EQ(GEAR_4, engine->gearController->getDesiredGear());

	// Wait 10ms
	// Because this is a different pin, the 500ms debounce timeout is not in play.
	eth.moveTimeForwardAndInvokeEventsUs(10000);
	// Press downshift button for 200ms
	blipGearControllerPin(&eth, engineConfiguration->tcuDownshiftButtonPin, 200000);

	ASSERT_EQ(GEAR_3, engine->gearController->getDesiredGear());

	// Wait 10ms
	// This shouldn't be long enough for the debounce to have reset,
	// so the downshift won't trigger until ~490ms after pressing the button.
	eth.moveTimeForwardAndInvokeEventsUs(10000);
	// Press downshift button for 1.2s
	blipGearControllerPin(&eth, engineConfiguration->tcuDownshiftButtonPin, 1200000);

	ASSERT_EQ(GEAR_1, engine->gearController->getDesiredGear());
}

TEST(tcu, testGenericGC) {
	EngineTestHelper eth(engine_type_e::TCU_4R70W);
	engineConfiguration->gearControllerMode = GearControllerMode::Generic;
	initGearController();

	// Need to set some engine settings for airmass calc
	engineConfiguration->cylindersCount = 8.0;

	// pinMode is PI_PULLUP, so true = off
	setMockState(engineConfiguration->tcuUpshiftButtonPin, true);
	setMockState(engineConfiguration->tcuDownshiftButtonPin, true);
	setMockState(engineConfiguration->tcu_rangeInput[1], true);
	setMockState(engineConfiguration->tcu_rangeInput[2], true);

	ASSERT_NE(nullptr, engine->gearController);
	ASSERT_EQ(NEUTRAL, engine->gearController->getDesiredGear());

	Sensor::setMockValue(SensorType::VehicleSpeed, 55);
	Sensor::setMockValue(SensorType::Rpm, 2500);
	Sensor::setMockValue(SensorType::DriverThrottleIntent, 15);
	Sensor::setMockValue(SensorType::Maf, 0.1f);

	engine->gearController->update();
	// Make sure we stay in neutral with undefined range selector pins
	ASSERT_EQ(NEUTRAL, engine->gearController->getDesiredGear());

	Sensor::setMockValue(SensorType::RangeInput1, 2000);
	engine->gearController->update();
	ASSERT_EQ(GEAR_2, engine->gearController->getDesiredGear());
}

static void settleTransmission(EngineTestHelper& eth, Generic4TransmissionController& controller, gear_e gear) {
	controller.update(gear);
	eth.moveTimeForwardAndInvokeEventsUs(1000000);
	controller.update(gear);
	controller.update(gear);
}

TEST(tcu, torqueConverterUnlockAndHysteresis) {
	EngineTestHelper eth(engine_type_e::TCU_4R70W);
	Generic4TransmissionController controller;
	controller.init();
	Sensor::setMockValue(SensorType::DriverThrottleIntent, 11);
	Sensor::setMockValue(SensorType::VehicleSpeed, 60);
	settleTransmission(eth, controller, GEAR_4);
	ASSERT_EQ(100, controller.torqueConverterDuty);
	ASSERT_EQ(1, enginePins.tcuTccOnoffSolenoid.currentLogicValue);

	Sensor::setMockValue(SensorType::VehicleSpeed, 35);
	controller.update(GEAR_4);
	EXPECT_EQ(100, controller.torqueConverterDuty);

	Sensor::setMockValue(SensorType::VehicleSpeed, 20);
	controller.update(GEAR_4);
	EXPECT_EQ(0, controller.torqueConverterDuty);
	EXPECT_EQ(0, enginePins.tcuTccOnoffSolenoid.currentLogicValue);

	Sensor::setMockValue(SensorType::VehicleSpeed, 35);
	controller.update(GEAR_4);
	EXPECT_EQ(0, controller.torqueConverterDuty);
}

TEST(tcu, torqueConverterBrakeAndInvalidSensors) {
	EngineTestHelper eth(engine_type_e::TCU_4R70W);
	Generic4TransmissionController controller;
	controller.init();
	Sensor::setMockValue(SensorType::DriverThrottleIntent, 11);
	Sensor::setMockValue(SensorType::VehicleSpeed, 60);
	settleTransmission(eth, controller, GEAR_4);
	ASSERT_EQ(100, controller.torqueConverterDuty);

	engine->engineState.lua.brakePedalState = true;
	controller.update(GEAR_4);
	EXPECT_EQ(0, controller.torqueConverterDuty);
	EXPECT_EQ(0, enginePins.tcuTccOnoffSolenoid.currentLogicValue);
	engine->engineState.lua.brakePedalState = false;
	controller.update(GEAR_4);
	ASSERT_EQ(100, controller.torqueConverterDuty);

	Sensor::resetMockValue(SensorType::VehicleSpeed);
	controller.update(GEAR_4);
	EXPECT_EQ(0, enginePins.tcuTccOnoffSolenoid.currentLogicValue);
	Sensor::setMockValue(SensorType::VehicleSpeed, 60);
	controller.update(GEAR_4);
	ASSERT_EQ(100, controller.torqueConverterDuty);

	Sensor::resetMockValue(SensorType::DriverThrottleIntent);
	controller.update(GEAR_4);
	EXPECT_EQ(0, enginePins.tcuTccOnoffSolenoid.currentLogicValue);
	Sensor::setMockValue(SensorType::DriverThrottleIntent, 11);
	controller.update(GEAR_4);
	ASSERT_EQ(100, controller.torqueConverterDuty);

	controller.update(GEAR_3);
	EXPECT_EQ(0, controller.torqueConverterDuty);
	EXPECT_EQ(0, enginePins.tcuTccOnoffSolenoid.currentLogicValue);
}

TEST(tcu, gmTccPwmFollowsLockRequest) {
	EngineTestHelper eth(engine_type_e::TCU_4R70W);
	engineConfiguration->tcu_tcc_pwm_solenoid = Gpio::D15;
	engineConfiguration->tcu_tcc_pwm_solenoid_freq = 32;
	engineConfiguration->tcu_32_solenoid_pin = Gpio::D11;
	engineConfiguration->tcu_32_solenoid_freq = 50;
	Gm4l6xTransmissionController controller;
	controller.init();
	Sensor::setMockValue(SensorType::DriverThrottleIntent, 11);
	Sensor::setMockValue(SensorType::VehicleSpeed, 60);
	settleTransmission(eth, controller, GEAR_4);
	ASSERT_EQ(1, enginePins.tcuTccOnoffSolenoid.currentLogicValue);
	EXPECT_EQ(1, enginePins.tcuTccPwmSolenoid.currentLogicValue);

	engine->engineState.lua.brakePedalState = true;
	controller.update(GEAR_4);
	EXPECT_EQ(0, enginePins.tcuTccPwmSolenoid.currentLogicValue);
	engine->engineState.lua.brakePedalState = false;

	controller.update(GEAR_4);
	ASSERT_EQ(1, enginePins.tcuTccPwmSolenoid.currentLogicValue);
	Sensor::setMockValue(SensorType::VehicleSpeed, 20);
	controller.update(GEAR_4);
	EXPECT_EQ(0, enginePins.tcuTccPwmSolenoid.currentLogicValue);
}

TEST(tcu, gm32UsesSharedShiftState) {
	EngineTestHelper eth(engine_type_e::TCU_4R70W);
	engineConfiguration->tcu_tcc_pwm_solenoid = Gpio::D15;
	engineConfiguration->tcu_tcc_pwm_solenoid_freq = 32;
	engineConfiguration->tcu_32_solenoid_pin = Gpio::D11;
	engineConfiguration->tcu_32_solenoid_freq = 50;
	for (size_t i = 0; i < efi::size(config->tcu_32SpeedBins); i++) {
		config->tcu_32SpeedBins[i] = i * 10;
		config->tcu_32Vals[i] = 100;
	}
	Gm4l6xTransmissionController controller;
	controller.init();
	Sensor::setMockValue(SensorType::VehicleSpeed, 30);
	settleTransmission(eth, controller, GEAR_3);
	controller.update(GEAR_2);
	ASSERT_TRUE(controller.isShifting);
	EXPECT_EQ(1, enginePins.tcu32Solenoid.currentLogicValue);

	Sensor::resetMockValue(SensorType::VehicleSpeed);
	controller.update(GEAR_2);
	EXPECT_EQ(0, enginePins.tcu32Solenoid.currentLogicValue);
	Sensor::setMockValue(SensorType::VehicleSpeed, 30);
	controller.update(GEAR_2);
	ASSERT_EQ(1, enginePins.tcu32Solenoid.currentLogicValue);
	settleTransmission(eth, controller, GEAR_2);
	EXPECT_FALSE(controller.isShifting);
	EXPECT_EQ(0, enginePins.tcu32Solenoid.currentLogicValue);
}
