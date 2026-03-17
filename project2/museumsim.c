#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>

#include "museumsim.h"

struct shared_data {
	//mutex for synchronization 
	pthread_mutex_t mutex;
	//counter for how many visitors/guides are *inside* the museum waiting to enter
	int visitors_inside_museum;
	int guides_inside_museum;
	//conditions for synchronization
	pthread_cond_t guides_condition;
	pthread_cond_t visitors_condition;
	//condition for guide to leave
	pthread_cond_t guide_leave_condition;
	//boolean for if a guide has entered the museum
	bool guide_entered;
};

static struct shared_data shared;


/**
 * Set up the shared variables for your implementation.
 * 
 * `museum_init` will be called before any threads of the simulation
 * are spawned.
 */
void museum_init(int num_guides, int num_visitors)
{
	//initialize mutex and conditions
	pthread_mutex_init(&shared.mutex, NULL);
	pthread_cond_init(&shared.guides_condition, NULL);
	pthread_cond_init(&shared.visitors_condition, NULL);
	pthread_cond_init(&shared.guide_leave_condition, NULL);
	//there are initially 0 visitors and guides inside the museum
	shared.visitors_inside_museum = 0;
	shared.guides_inside_museum = 0;
	//there are initially no guides who entered the museum
	shared.guide_entered = false;	
}


/**
 * Tear down the shared variables for your implementation.
 * 
 * `museum_destroy` will be called after all threads of the simulation
 * are done executing.
 */
void museum_destroy()
{
	//destroy the mutex and conditions
	pthread_mutex_destroy(&shared.mutex);
	pthread_cond_destroy(&shared.guides_condition);
	pthread_cond_destroy(&shared.visitors_condition);
	pthread_cond_destroy(&shared.guide_leave_condition);
	//reset value of visitors/guides inside the museum
	shared.visitors_inside_museum = 0;
	shared.guides_inside_museum = 0;
	//reset back to no guides have entered the museum
	shared.guide_entered = false;
}


/**
 * Implements the visitor arrival, touring, and leaving sequence.
 */
void visitor(int id)
{
	//visitor arrive
	visitor_arrives(id);
	pthread_mutex_lock(&shared.mutex);
	//if there are more than the maximum amount of visitors per guide, or if the previous guide hasn't left
	while (shared.visitors_inside_museum >= VISITORS_PER_GUIDE || shared.guide_entered) {
		//wait until the previous guide has left, and visitors are filling up for the next guide
		pthread_cond_wait(&shared.visitors_condition, &shared.mutex);
	}	
	//increment amount of visitors inside the museum
	shared.visitors_inside_museum++;
	pthread_mutex_unlock(&shared.mutex);
	
	pthread_mutex_lock(&shared.mutex);
	//if visitors have filled up to the maximum amount for a guide, but the guide has not entered
	if (shared.visitors_inside_museum == VISITORS_PER_GUIDE && shared.guide_entered == false) {
		//alert the guide
		pthread_cond_broadcast(&shared.guides_condition);
	}
	//as long as the guide hasn't entered
	while (!shared.guide_entered) {
		//wait for the guide to enter who will then alert visitors to join
		pthread_cond_wait(&shared.visitors_condition, &shared.mutex);
	}
	pthread_mutex_unlock(&shared.mutex);

	//visitor now has a guide and is touring the museum
	visitor_tours(id);

	pthread_mutex_lock(&shared.mutex);
	//visitor has finished touring and leaves
	visitor_leaves(id);
	//decrement amount of visitors inside museum after leaving
	shared.visitors_inside_museum--;
	pthread_mutex_unlock(&shared.mutex);
	//if there are no more visitors left inside the museum
	if (shared.visitors_inside_museum == 0) {
		//alert the guide and allow them to leave
		pthread_cond_broadcast(&shared.guide_leave_condition);
	}
}

/**
 * Implements the guide arrival, entering, admitting, and leaving sequence.
 */
void guide(int id)
{
	//guide arrives
	guide_arrives(id);
	pthread_mutex_lock(&shared.mutex);
	//if museum has already reached the maximum amount of guides at one time
	while (shared.guides_inside_museum >= GUIDES_ALLOWED_INSIDE) {
		//wait until that guide has left
		pthread_cond_wait(&shared.guides_condition, &shared.mutex);
	}
	//increment counter of guides inside museum
	shared.guides_inside_museum++;
	pthread_mutex_unlock(&shared.mutex);

	pthread_mutex_lock(&shared.mutex);
	//while the visitors are not filled to the maximum amount per guide
	while (shared.visitors_inside_museum < VISITORS_PER_GUIDE) {
		//wait for visitor to alert guide that they are ready
		pthread_cond_wait(&shared.guides_condition, &shared.mutex);
	}
	pthread_mutex_unlock(&shared.mutex);

	pthread_mutex_lock(&shared.mutex);
	//the guide is ready to enter
	guide_enters(id);
	//the guide has now entered
	shared.guide_entered = true;
	//alerts visitors that guide has entered so visitors can join
	pthread_cond_broadcast(&shared.visitors_condition);
	pthread_mutex_unlock(&shared.mutex);

	pthread_mutex_lock(&shared.mutex);
	//if not all visitors who entered have left
	while (shared.visitors_inside_museum != 0) {
		//the last visitor to leave will alert the guide
		pthread_cond_wait(&shared.guide_leave_condition, &shared.mutex);
	}
	//last visitor have left, guide can now leave
	guide_leaves(id);
	//decrement counter of guides inside the museum
	shared.guides_inside_museum--;
	//the guide is now no longer in the museum
	shared.guide_entered = false;
	//alert next round of visitors that the current group is done so the next round of visitors can start going inside
	pthread_cond_broadcast(&shared.visitors_condition);
	//alert next guide that the current group is done so they can go inside
	pthread_cond_broadcast(&shared.guides_condition);
	pthread_mutex_unlock(&shared.mutex);
}
