#ifndef SoundRender_TargetAH
#define SoundRender_TargetAH
#pragma once

#include "SoundRender_Target.h"
#include "SoundRender_CoreA.h"

class CSoundRender_TargetA: public CSoundRender_Target
{
	typedef CSoundRender_Target	inherited;

// OpenAL
public:
    ALuint						pSource;
	ALuint						pBuffers[sdef_target_count];
    float						cache_gain;
    float						cache_pitch;
    ALuint						Slot;
	ALuint						lowpass = 0;				// owned filter object
	ALuint						applied_filter = AL_FILTER_NULL;
	float						cache_gain_hf = 1.f;

    ALuint						buf_block;
private:
	void						fill_block				(ALuint BufferID);
	void						apply_lowpass			(float gain_hf);
public:
								CSoundRender_TargetA	();
	virtual 					~CSoundRender_TargetA	();

			void				SetSlot					(ALuint NewSlot);
	virtual bool				_initialize				();
	virtual void				_destroy				();
	virtual void				_restart				();

	virtual void				start					(CSoundRender_Emitter* E);
	virtual void				render					();
	virtual void				rewind					();
	virtual void				stop					();
	virtual void				update					();
	virtual void				fill_parameters			();
			void				source_changed			();
};
#endif