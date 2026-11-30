/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   monitor.c                                          :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rpanetta <rpanetta@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/28 18:17:29 by rpanetta          #+#    #+#             */
/*   Updated: 2026/11/28 18:17:29 by rpanetta         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

// Has this coder burned out?
// Read last_compile_start while holding the coder’s lock.
// Calculate how much time has passed since the coder started
// their last compilation. If the elapsed time is at least
// time_to_burnout, the coder has burned out
static int  has_coder_burned_out(t_simulation *simulation, t_coder *coder)
{
    long long   last_start;
    long long   elapsed_time;

    pthread_mutex_lock(&coder->data_mutex);
    last_start = coder->last_compile_start;
    pthread_mutex_unlock(&coder->data_mutex);
    elapsed_time = get_current_time_ms() - last_start;
    if (elapsed_time >= simulation->config.time_to_burnout)
        return (1);
    return (0);
}

// Check all coders: loop through the coders. When find the
// first coder who has burned out, call stop_simulation and
// print burned out only if it returns 1.
// stop_simulation returns 1 only if this call stopped the simulation.
// This ensures burned out is printed at most once, and only
// when burnout is what stopped the simulation.
// Return 1 if any coder burned out, or 0 if all coders are fine
static int  check_burnout(t_simulation *simulation)
{
    int     index;
    t_coder *coder;

    index = 0;
    while (index < simulation->config.number_of_coders)
    {
        coder = &simulation->coders[index];
        if (has_coder_burned_out(simulation, coder) == 1)
        {
            if (stop_simulatio(simulation) == 1)
                print_burnout(simulation, idex);
            return (1);
        }
        index++;
    }
    return (0);
}

// coders finished: all_compiled = 1
// If any coder has completed fewer compilations than required,
// set all_compiled to 0.
// If all_compiled is still 1 after checking every coder,
// everyone has met the compilation requirement
static int  check_all_compiled(t_simulation *simulation)
{
    int     index;
    int     all_compiled;
    int     required;
    t_coder *coder;

    index = 0;
    all_compiled = 1;
    required = simulation->config.number_of_compiles_required;
    while (index < simulation->config.number_of_coders)
    {
        coder = &simulation->coders[index];
        pthread_mutex_lock(&coder->data_mutex);
        if (coder->compile_count < required)
            all_compiled = 0;
        pthread_mutex_unlock(&coder->data_mutex);
        index++;
    }
    if (all_compiled == 1)
        stop_simulation(simulation);
    return (all_compiled);
}

// The order is important: first check if everyone finished,
// then if anyone burned out
void    *monitor_routine(void *argument)
{
    t_simulation    *simulation;

    simulation = (t_simulation *)argument;
    while (is_simulation_stopped(simulation) == 0)
    {
        if (check_all_compiled(simulation) == 1)
            break;
        if (check_burnout(simulation) == 1)
            break;
        usleep(500);
    }
    return (NULL);
}
