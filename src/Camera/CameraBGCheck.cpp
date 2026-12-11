#include <Camera/Camera.hpp>
#include <Camera/CameraKindParam.hpp>
#include <Map/Map.hpp>
#include <Map/MapData.hpp>
#include <Map/MapCollisionData.hpp>
#include <Camera/cameralib.hpp>
#include <Camera/camerasave.hpp>
#include <MarioUtil/MapUtil.hpp>
#include <JSystem/JMath.hpp>
#include <macros.h>

void CPolarSubCamera::calcInHouseNoSub_()
{
	if (unk2CA != -1) {
		unk2C8 = unk2CA;
		if ((f32)unk2CC < (f32)mSaveEx->mInHouseMinFrame.get())
			unk2CC += 1;
	} else if (unk2C8 != -1) {
		if ((f32)unk2CC < (f32)mSaveEx->mInHouseMinFrame.get()) {
			unk2CC += 1;
		} else {
			unk2C8 = -1;
			unk2CC = 0;
		}
	}
}

void CPolarSubCamera::calcInHouseNo_(bool force_check)
{
	if (shouldCheckInHouseNo(force_check)) {
		if (isInHouseCheckDisabled()) {
			unk2CA = -1;
			calcInHouseNoSub_();
			return;
		}

		JGeometry::TVec3<f32> sampleGrid[2][9];
		JGeometry::TVec3<f32> probePos;
		S16Vec nearPlaneAngles;

		CLBCalcNearNinePos(sampleGrid[0], &nearPlaneAngles, unk124, unk148,
		                   getFinalAngleZ(), mNear, mFovy, mAspect);

		f32 forwardOffset = unk2C4;
		for (int point = 0; point < ARRAY_COUNT(sampleGrid[0]); ++point) {
			for (int plane = 1; plane < ARRAY_COUNT(sampleGrid); ++plane) {
				sampleGrid[plane][point].scaleAdd(forwardOffset, unk25C,
				                                  sampleGrid[0][point]);
			}
		}

		f32 heightStep = unk2C0;
		for (int point = 0; point < ARRAY_COUNT(sampleGrid[0]); ++point) {
			for (int plane = 0; plane < ARRAY_COUNT(sampleGrid); ++plane) {
				f32 depthBelowSample = 0.0f;
				for (int level = 0; level < 2; ++level) {
					const TBGCheckData* ground;
					const JGeometry::TVec3<f32>& sample
					    = sampleGrid[plane][point];
					probePos.x = sample.x;
					probePos.y = -78.0f + (sample.y - depthBelowSample);
					probePos.z = sample.z;
					gpMap->checkGroundIgnoreWaterSurface(probePos, &ground);
					if (ground && ground->isOob()) {
						unk2CA = ground->getData();
						calcInHouseNoSub_();
						return;
					}

					depthBelowSample += heightStep;
				}
			}
		}
		unk2CA = -1;
	}

	calcInHouseNoSub_();
}

bool CPolarSubCamera::isNeedGroundCheck_()
{
	bool result = true;
	if (mMode == CAMERA_MODE_REPRODUCE_DEMO
	    || (isLButtonCameraSpecifyMode(mMode) && !isNowInbetween() ? true
	                                                               : false)
	    || isRailCameraSpecifyMode(mMode) || mMode == CAMERA_MODE_MULTI_PLAYER
	    || unk278 != 0) {
		result = false;
	} else if (mMode != CAMERA_MODE_SLIDER
	           && (isNormalCameraSpecifyMode(mMode)
	               || isTowerCameraSpecifyMode(mMode))) {
		f32 distY = mPosition.y - mTarget.y;
		f32 nearY
		    = mCurrentParams->mDistMin * JMASSin(mCurrentParams->mXAngleMin);
		f32 farY
		    = mCurrentParams->mDistMax * JMASSin(mCurrentParams->mXAngleMax);
		if (distY > 1.25f * (nearY > farY ? nearY : farY)) {
			result = false;
			if (unk278 < 120)
				unk278 = 120;
		}
	}
	return result;
}

bool CPolarSubCamera::isNeedRoofCheck_() const
{
	bool result = true;
	// TODO: inline for the ternary thing
	if (mMode == CAMERA_MODE_REPRODUCE_DEMO
	    || (isLButtonCameraSpecifyMode(mMode) && !isNowInbetween() ? true
	                                                               : false)
	    || isRailCameraSpecifyMode(mMode) || mMode == CAMERA_MODE_MULTI_PLAYER
	    || unk27A != 0)
		result = false;

	return result;
}

bool CPolarSubCamera::isNeedWallCheck_() const
{
	bool result = true;
	if (mMode == CAMERA_MODE_REPRODUCE_DEMO || isLButtonCameraSpecifyMode(mMode)
	    || isLButtonCameraInbetween() || isTalkCameraSpecifyMode(mMode)
	    || isTalkCameraInbetween() || isRailCameraSpecifyMode(mMode)
	    || mMode == CAMERA_MODE_MULTI_PLAYER
	    || mMode == CAMERA_MODE_UNDER_GROUND || (unk64 & CAMERA_FLAG_UNK4)) {
		result = false;
	}
	return result;
}

static bool shouldClipFabricated(const TBGCheckData* data)
{
	bool result = false;

	if (data != nullptr && data->isLegal() && data->isCameraWontClip())
		result = true;

	return result;
}

bool CPolarSubCamera::execWallCheck_(Vec* param_1)
{
	bool moved = false;
	f32 radius = mSaveEx->mSLWallCheckRadius.get();
	if (radius > 0.0f) {
		TBGWallCheckRecord record(mCurrentTarget.mPosition.x,
		                          mPreviousTarget.mPosition.y + 10.0f,
		                          mCurrentTarget.mPosition.z, radius, 4, 0);

		if (gpMap->isTouchedWallsAndMoveXZ(&record)) {
			for (int i = 0, n = record.mResultWallsNum; i < n; ++i) {
				TBGCheckData* wall = record.mResultWalls[i];
				if (shouldClipFabricated(wall)) {
					JGeometry::TVec3<f32> wallPos[2];
					wallPos[1] = mCurrentTarget.mPosition;
					wallPos[0] = wallPos[1];

					f32 sd
					    = wall->mPlaneDistance + wallPos[0].dot(wall->mNormal);
					f32 normalX = wall->mNormal.x;
					f32 normalZ = wall->mNormal.z;
					f32 absSd   = CLBAbs(sd);
					if (absSd < radius) {
						moved    = true;
						f32 push = radius - sd;
						f32 cameraPush
						    = push * mSaveEx->mSLWallRevisionRatio.get();
						wallPos[0].x += cameraPush * normalX;
						wallPos[0].z += cameraPush * normalZ;
						mCurrentTarget.mPosition.x = wallPos[0].x;
						mCurrentTarget.mPosition.z = wallPos[0].z;
						wallPos[1].x += push * wall->mNormal.x;
						wallPos[1].z += push * wall->mNormal.z;
						param_1->x = wallPos[1].x;
						param_1->z = wallPos[1].z;
					}
				}
			}
		}
	}
	return moved;
}

bool CPolarSubCamera::execRoofCheck_(Vec param_1)
{
	bool moved               = false;
	bool skipCheck           = false;
	const TBGCheckData* roof = nullptr;
	f32 roofHeight           = 0.0f;

	if (!SMS_GetMonteVillageAreaInMario()
	    && !gpCamera->isMode(CAMERA_MODE_MONTE_HANG)) {
		roofHeight = -512.5f;
		skipCheck  = true;
	} else {
		roofHeight = gpMap->checkRoof(param_1.x,
		                              mPreviousTarget.mPosition.y
		                                  - mSaveEx->mSLRoofChangeY.get(),
		                              param_1.z, &roof);
	}

	if (skipCheck || shouldClipFabricated(roof)) {
		f32 offsetRoofHeight = roofHeight - mSaveEx->mSLRoofHeight.get();
		if (mCurrentTarget.mPosition.y > offsetRoofHeight) {
			mCurrentTarget.mPosition.y = offsetRoofHeight;
			moved                      = true;
		}
	}
	return moved;
}

bool CPolarSubCamera::execGroundCheck_(Vec param_1)
{
	bool moved = false;
	const TBGCheckData* ground;
	f32 groundChg = mSaveEx->mGroundChangeY.get();
	f32 groundOff = CLBLinearInbetween<f32>(
	    mSaveEx->mSLGroundHeightNormal.get(),
	    mSaveEx->mSLGroundHeightReadyGun.get(), unk2AC->unk8);

	if (mMode == CAMERA_MODE_SLIDER) {
		// Another max function?
		groundChg = groundChg > 200.0f ? groundChg : 200.0f;
		groundOff = groundOff > 400.0f ? groundOff : 400.0f;
	}

	f32 groundY = gpMap->checkGroundIgnoreWaterSurface(
	    param_1.x, mPreviousTarget.mPosition.y + groundChg, param_1.z, &ground);

	if (shouldClipFabricated(ground)) {
		if (mCurrentTarget.mPosition.y < groundY + groundOff) {
			mCurrentTarget.mPosition.y = groundY + groundOff;
			moved                      = true;
		}
	}
	return moved;
}
